// Type definitions for CP

export error GqlErr { SyntaxError, UnexpectedToken, UnexpectedEof, ValidationError, UnknownField, UnknownType, UnknownFragment, UnknownVariable, FragmentCycle, DepthLimitExceeded, ComplexityLimitExceeded, DirectiveLimitExceeded, TypeMismatch, MissingArgument, InvalidOperation, InvalidJson, InvalidWebSocketMessage, OutOfMemory }

export class Pos {
    line: usize,
    column: usize,
    fn init(line: usize, column: usize): Pos;
    fn eql(other: Pos): bool;
}

export enum PathSegmentKind {
    Field,
    Index
}

export class PathSegment {
    kind: PathSegmentKind,
    field_name: []u8,
    index_val: usize,
    fn field(alloc: std.mem.Allocator, name: string): !PathSegment;
    fn index(idx: usize): PathSegment;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ServerError {
    alloc: std.mem.Allocator,
    message: []u8,
    locations: std.ArrayListUnmanaged(Pos),
    path: std.ArrayListUnmanaged(PathSegment),
    fn init(alloc: std.mem.Allocator, message: string, pos: Pos?): !ServerError;
    fn deinit(_: auto);
    fn appendJson(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export enum ValueKind {
    Null,
    Boolean,
    Int,
    Float,
    String,
    Enum,
    List,
    Object
}

export class ObjectEntry {
    key: []u8,
    value: &mut Value,
}

export class Value {
    kind: ValueKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: []u8,
    list_val: std.ArrayListUnmanaged(*Value),
    obj_val: std.ArrayListUnmanaged(ObjectEntry),
    fn nullVal(): Value;
    fn boolean(v: bool): Value;
    fn intVal(v: i64): Value;
    fn floatVal(v: f64): Value;
    fn stringVal(alloc: std.mem.Allocator, s: string): !Value;
    fn enumVal(alloc: std.mem.Allocator, s: string): !Value;
    fn listVal(): Value;
    fn objectVal(): Value;
    fn listPush(_: auto, alloc: std.mem.Allocator, item: Value): !void;
    fn objectSet(_: auto, alloc: std.mem.Allocator, key: string, val: Value): !void;
    fn objectGet(key: string): (&mut Value)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Value;
    fn appendJson(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn appendEscapedJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: string): !void;
export enum OperationType {
    Query,
    Mutation,
    Subscription
}

export enum SelectionKind {
    Field,
    FragmentSpread,
    InlineFragment
}

export class ArgNode {
    name: []u8,
    value: Value,
    var_name: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DirectiveNode {
    name: []u8,
    arguments: std.ArrayListUnmanaged(ArgNode),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Selection {
    kind: SelectionKind,
    pos: Pos,
    alias: ([]u8)?,
    name: []u8,
    arguments: std.ArrayListUnmanaged(ArgNode),
    directives: std.ArrayListUnmanaged(DirectiveNode),
    selection_set: std.ArrayListUnmanaged(Selection),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn responseKey(): string;
}

export class VariableDef {
    name: []u8,
    type_name: []u8,
    default_value: Value?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OperationDef {
    op_type: OperationType,
    name: ([]u8)?,
    pos: Pos,
    variables: std.ArrayListUnmanaged(VariableDef),
    directives: std.ArrayListUnmanaged(DirectiveNode),
    selection_set: std.ArrayListUnmanaged(Selection),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FragmentDef {
    name: []u8,
    type_condition: []u8,
    pos: Pos,
    selection_set: std.ArrayListUnmanaged(Selection),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExecutableDocument {
    alloc: std.mem.Allocator,
    operations: std.ArrayListUnmanaged(OperationDef),
    fragments: std.ArrayListUnmanaged(FragmentDef),
    fn init(alloc: std.mem.Allocator): ExecutableDocument;
    fn deinit(_: auto);
    fn findFragment(name: string): (&FragmentDef)?;
}

export class GqlParser {
    alloc: std.mem.Allocator,
    src: string,
    pos: usize,
    line: usize,
    col: usize,
    fn init(alloc: std.mem.Allocator, src: string): GqlParser;
    fn curPos(): Pos;
    fn advance(_: auto);
    fn skipIgnored(_: auto);
    fn peek(_: auto): u8;
    fn expectChar(_: auto, expected: u8): !void;
    fn readName(_: auto): !&[]u8;
    fn parseStringLiteral(_: auto): ![]u8;
    fn parseValue(_: auto): !Value;
    fn parseArguments(_: auto): !std.ArrayListUnmanaged(ArgNode);
    fn parseDirectives(_: auto): !std.ArrayListUnmanaged(DirectiveNode);
    fn parseSelectionSet(_: auto): !std.ArrayListUnmanaged(Selection);
    fn readTypeRef(_: auto): ![]u8;
    fn parseVariableDefs(_: auto): !std.ArrayListUnmanaged(VariableDef);
    fn parseDocument(alloc: std.mem.Allocator, src: string): !ExecutableDocument;
}

export enum TypeKind {
    Scalar,
    Object,
    Interface,
    Union,
    Enum,
    InputObject
}

export class MetaInputValue {
    name: []u8,
    type_ref: []u8,
    default_value: ([]u8)?,
    description: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MetaField {
    name: []u8,
    type_ref: []u8,
    description: ([]u8)?,
    args: std.ArrayListUnmanaged(MetaInputValue),
    deprecated_reason: ([]u8)?,
    fn init(alloc: std.mem.Allocator, name: string, type_ref: string): !MetaField;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addArg(_: auto, alloc: std.mem.Allocator, name: string, type_ref: string): !void;
}

export class MetaType {
    kind: TypeKind,
    name: []u8,
    description: ([]u8)?,
    fields: std.ArrayListUnmanaged(MetaField),
    enum_values: std.ArrayListUnmanaged([]u8),
    possible_types: std.ArrayListUnmanaged([]u8),
    fn init(alloc: std.mem.Allocator, kind: TypeKind, name: string): !MetaType;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addField(_: auto, alloc: std.mem.Allocator, field: MetaField): !void;
    fn addEnumValue(_: auto, alloc: std.mem.Allocator, val: string): !void;
    fn hasField(name: string): bool;
}

export class Registry {
    alloc: std.mem.Allocator,
    query_type: []u8,
    mutation_type: ([]u8)?,
    subscription_type: ([]u8)?,
    types: std.ArrayListUnmanaged(MetaType),
    fn init(alloc: std.mem.Allocator, query_type: string): !Registry;
    fn deinit(_: auto);
    fn registerType(_: auto, mt: MetaType): !void;
    fn getType(name: string): (&MetaType)?;
    fn exportSdl(alloc: std.mem.Allocator): ![]u8;
}

export class QueryMetrics {
    depth: usize,
    complexity: usize,
    directives: usize,
}

export fn analyzeSelectionSet(doc: &ExecutableDocument, sels: &[]Selection, cur_depth: usize, metrics: &mut QueryMetrics);
export fn analyzeDocument(doc: &ExecutableDocument): QueryMetrics;
export fn validateDocument(doc: &ExecutableDocument, max_depth: usize?, max_complexity: usize?, max_directives: usize?): !QueryMetrics;
export class Request {
    query: string,
    operation_name: string?,
    variables: Value?,
    fn init(query: string): Request;
}

export class Response {
    alloc: std.mem.Allocator,
    data: Value,
    errors: std.ArrayListUnmanaged(ServerError),
    fn ok(alloc: std.mem.Allocator, data: Value): Response;
    fn fromError(alloc: std.mem.Allocator, msg: string, pos: Pos?): !Response;
    fn deinit(_: auto);
    fn isOk(): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class Schema {
    alloc: std.mem.Allocator,
    registry: Registry,
    root_data: Value,
    max_depth: usize?,
    max_complexity: usize?,
    fn init(alloc: std.mem.Allocator, query_type: string): !Schema;
    fn deinit(_: auto);
    fn setRootField(_: auto, field_name: string, val: Value): !void;
    fn limitDepth(_: auto, d: usize);
    fn limitComplexity(_: auto, c: usize);
    fn sdl(alloc: std.mem.Allocator): ![]u8;
    fn evalDirectives(s: &Selection, vars: Value?): bool;
    fn executeSelectionSet(alloc: std.mem.Allocator, doc: &ExecutableDocument, sels: &[]Selection, current_val: &Value, type_name: string, vars: Value?, out_obj: &mut Value): !void;
    fn execute(alloc: std.mem.Allocator, req: Request): !Response;
}

export class DataLoaderCache {
    alloc: std.mem.Allocator,
    entries: std.StringHashMapUnmanaged(Value),
    hits: u64,
    misses: u64,
    fn init(alloc: std.mem.Allocator): DataLoaderCache;
    fn deinit(_: auto);
    fn put(_: auto, key: string, val: Value): !void;
    fn get(_: auto, key: string): (&Value)?;
}

export class PageInfo {
    has_previous_page: bool,
    has_next_page: bool,
    start_cursor: ([]u8)?,
    end_cursor: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum WsMessageType {
    ConnectionInit,
    ConnectionAck,
    Ping,
    Pong,
    Subscribe,
    Next,
    Error,
    Complete
}

export fn encodeWsGqlMessage(alloc: std.mem.Allocator, msg_type: WsMessageType, id: string?, payload_json: string?): ![]u8;
export class ValidationIssue {
    rule: string,
    field: string,
    message: string,
    line: usize,
    column: usize,
    severity: u8,
    fn init(): ValidationIssue;
    fn withRule(_: auto, val: string): &mut ValidationIssue;
    fn getRule(): string;
    fn withField(_: auto, val: string): &mut ValidationIssue;
    fn getField(): string;
    fn withMessage(_: auto, val: string): &mut ValidationIssue;
    fn getMessage(): string;
    fn withLine(_: auto, val: usize): &mut ValidationIssue;
    fn getLine(): usize;
    fn withColumn(_: auto, val: usize): &mut ValidationIssue;
    fn getColumn(): usize;
    fn withSeverity(_: auto, val: u8): &mut ValidationIssue;
    fn getSeverity(): u8;
    fn reset(_: auto);
    fn eql(other: ValidationIssue): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class NumericRangeRule {
    min_val: i64,
    max_val: i64,
    exclusive_min: bool,
    exclusive_max: bool,
    multiple_of: i64,
    fn init(): NumericRangeRule;
    fn withMinVal(_: auto, val: i64): &mut NumericRangeRule;
    fn getMinVal(): i64;
    fn withMaxVal(_: auto, val: i64): &mut NumericRangeRule;
    fn getMaxVal(): i64;
    fn withExclusiveMin(_: auto, val: bool): &mut NumericRangeRule;
    fn getExclusiveMin(): bool;
    fn withExclusiveMax(_: auto, val: bool): &mut NumericRangeRule;
    fn getExclusiveMax(): bool;
    fn withMultipleOf(_: auto, val: i64): &mut NumericRangeRule;
    fn getMultipleOf(): i64;
    fn reset(_: auto);
    fn eql(other: NumericRangeRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StringLengthRule {
    min_bytes: usize,
    max_bytes: usize,
    min_chars: usize,
    max_chars: usize,
    require_email: bool,
    require_url: bool,
    fn init(): StringLengthRule;
    fn withMinBytes(_: auto, val: usize): &mut StringLengthRule;
    fn getMinBytes(): usize;
    fn withMaxBytes(_: auto, val: usize): &mut StringLengthRule;
    fn getMaxBytes(): usize;
    fn withMinChars(_: auto, val: usize): &mut StringLengthRule;
    fn getMinChars(): usize;
    fn withMaxChars(_: auto, val: usize): &mut StringLengthRule;
    fn getMaxChars(): usize;
    fn withRequireEmail(_: auto, val: bool): &mut StringLengthRule;
    fn getRequireEmail(): bool;
    fn withRequireUrl(_: auto, val: bool): &mut StringLengthRule;
    fn getRequireUrl(): bool;
    fn reset(_: auto);
    fn eql(other: StringLengthRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ListLengthRule {
    min_items: usize,
    max_items: usize,
    unique_items: bool,
    fn init(): ListLengthRule;
    fn withMinItems(_: auto, val: usize): &mut ListLengthRule;
    fn getMinItems(): usize;
    fn withMaxItems(_: auto, val: usize): &mut ListLengthRule;
    fn getMaxItems(): usize;
    fn withUniqueItems(_: auto, val: bool): &mut ListLengthRule;
    fn getUniqueItems(): bool;
    fn reset(_: auto);
    fn eql(other: ListLengthRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn validateMinimum(val: i64, min_v: i64): bool;
export fn validateMaximum(val: i64, max_v: i64): bool;
export fn validateMultipleOf(val: i64, factor: i64): bool;
export fn validateMinLength(s: string, min_len: usize): bool;
export fn validateMaxLength(s: string, max_len: usize): bool;
export fn validateEmail(s: string): bool;
export fn validateUrl(s: string): bool;
export class LoneAnonymousOpRule {
    op_count: usize,
    has_anonymous: bool,
    violations: usize,
    line: usize,
    column: usize,
    fn init(): LoneAnonymousOpRule;
    fn withOpCount(_: auto, val: usize): &mut LoneAnonymousOpRule;
    fn getOpCount(): usize;
    fn withHasAnonymous(_: auto, val: bool): &mut LoneAnonymousOpRule;
    fn getHasAnonymous(): bool;
    fn withViolations(_: auto, val: usize): &mut LoneAnonymousOpRule;
    fn getViolations(): usize;
    fn withLine(_: auto, val: usize): &mut LoneAnonymousOpRule;
    fn getLine(): usize;
    fn withColumn(_: auto, val: usize): &mut LoneAnonymousOpRule;
    fn getColumn(): usize;
    fn reset(_: auto);
    fn eql(other: LoneAnonymousOpRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class UniqueOpNamesRule {
    checked_ops: usize,
    duplicates: usize,
    duplicate_name: string,
    line: usize,
    column: usize,
    fn init(): UniqueOpNamesRule;
    fn withCheckedOps(_: auto, val: usize): &mut UniqueOpNamesRule;
    fn getCheckedOps(): usize;
    fn withDuplicates(_: auto, val: usize): &mut UniqueOpNamesRule;
    fn getDuplicates(): usize;
    fn withDuplicateName(_: auto, val: string): &mut UniqueOpNamesRule;
    fn getDuplicateName(): string;
    fn withLine(_: auto, val: usize): &mut UniqueOpNamesRule;
    fn getLine(): usize;
    fn withColumn(_: auto, val: usize): &mut UniqueOpNamesRule;
    fn getColumn(): usize;
    fn reset(_: auto);
    fn eql(other: UniqueOpNamesRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class UniqueFragmentNamesRule {
    checked_frags: usize,
    duplicates: usize,
    duplicate_name: string,
    line: usize,
    column: usize,
    fn init(): UniqueFragmentNamesRule;
    fn withCheckedFrags(_: auto, val: usize): &mut UniqueFragmentNamesRule;
    fn getCheckedFrags(): usize;
    fn withDuplicates(_: auto, val: usize): &mut UniqueFragmentNamesRule;
    fn getDuplicates(): usize;
    fn withDuplicateName(_: auto, val: string): &mut UniqueFragmentNamesRule;
    fn getDuplicateName(): string;
    fn withLine(_: auto, val: usize): &mut UniqueFragmentNamesRule;
    fn getLine(): usize;
    fn withColumn(_: auto, val: usize): &mut UniqueFragmentNamesRule;
    fn getColumn(): usize;
    fn reset(_: auto);
    fn eql(other: UniqueFragmentNamesRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class NoUnusedFragmentsRule {
    defined_count: usize,
    used_count: usize,
    unused_name: string,
    violations: usize,
    fn init(): NoUnusedFragmentsRule;
    fn withDefinedCount(_: auto, val: usize): &mut NoUnusedFragmentsRule;
    fn getDefinedCount(): usize;
    fn withUsedCount(_: auto, val: usize): &mut NoUnusedFragmentsRule;
    fn getUsedCount(): usize;
    fn withUnusedName(_: auto, val: string): &mut NoUnusedFragmentsRule;
    fn getUnusedName(): string;
    fn withViolations(_: auto, val: usize): &mut NoUnusedFragmentsRule;
    fn getViolations(): usize;
    fn reset(_: auto);
    fn eql(other: NoUnusedFragmentsRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KnownFragmentNamesRule {
    spread_count: usize,
    unknown_count: usize,
    missing_name: string,
    line: usize,
    fn init(): KnownFragmentNamesRule;
    fn withSpreadCount(_: auto, val: usize): &mut KnownFragmentNamesRule;
    fn getSpreadCount(): usize;
    fn withUnknownCount(_: auto, val: usize): &mut KnownFragmentNamesRule;
    fn getUnknownCount(): usize;
    fn withMissingName(_: auto, val: string): &mut KnownFragmentNamesRule;
    fn getMissingName(): string;
    fn withLine(_: auto, val: usize): &mut KnownFragmentNamesRule;
    fn getLine(): usize;
    fn reset(_: auto);
    fn eql(other: KnownFragmentNamesRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class NoFragmentCyclesRule {
    visited_count: usize,
    cycle_detected: bool,
    cycle_entry: string,
    depth: usize,
    fn init(): NoFragmentCyclesRule;
    fn withVisitedCount(_: auto, val: usize): &mut NoFragmentCyclesRule;
    fn getVisitedCount(): usize;
    fn withCycleDetected(_: auto, val: bool): &mut NoFragmentCyclesRule;
    fn getCycleDetected(): bool;
    fn withCycleEntry(_: auto, val: string): &mut NoFragmentCyclesRule;
    fn getCycleEntry(): string;
    fn withDepth(_: auto, val: usize): &mut NoFragmentCyclesRule;
    fn getDepth(): usize;
    fn reset(_: auto);
    fn eql(other: NoFragmentCyclesRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FieldsOnCorrectTypeRule {
    checked_fields: usize,
    unknown_fields: usize,
    parent_type: string,
    field_name: string,
    fn init(): FieldsOnCorrectTypeRule;
    fn withCheckedFields(_: auto, val: usize): &mut FieldsOnCorrectTypeRule;
    fn getCheckedFields(): usize;
    fn withUnknownFields(_: auto, val: usize): &mut FieldsOnCorrectTypeRule;
    fn getUnknownFields(): usize;
    fn withParentType(_: auto, val: string): &mut FieldsOnCorrectTypeRule;
    fn getParentType(): string;
    fn withFieldName(_: auto, val: string): &mut FieldsOnCorrectTypeRule;
    fn getFieldName(): string;
    fn reset(_: auto);
    fn eql(other: FieldsOnCorrectTypeRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ScalarLeafsRule {
    checked_leaves: usize,
    missing_subsel: usize,
    forbidden_subsel: usize,
    type_name: string,
    fn init(): ScalarLeafsRule;
    fn withCheckedLeaves(_: auto, val: usize): &mut ScalarLeafsRule;
    fn getCheckedLeaves(): usize;
    fn withMissingSubsel(_: auto, val: usize): &mut ScalarLeafsRule;
    fn getMissingSubsel(): usize;
    fn withForbiddenSubsel(_: auto, val: usize): &mut ScalarLeafsRule;
    fn getForbiddenSubsel(): usize;
    fn withTypeName(_: auto, val: string): &mut ScalarLeafsRule;
    fn getTypeName(): string;
    fn reset(_: auto);
    fn eql(other: ScalarLeafsRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KnownTypeNamesRule {
    checked_types: usize,
    unknown_types: usize,
    missing_type: string,
    line: usize,
    fn init(): KnownTypeNamesRule;
    fn withCheckedTypes(_: auto, val: usize): &mut KnownTypeNamesRule;
    fn getCheckedTypes(): usize;
    fn withUnknownTypes(_: auto, val: usize): &mut KnownTypeNamesRule;
    fn getUnknownTypes(): usize;
    fn withMissingType(_: auto, val: string): &mut KnownTypeNamesRule;
    fn getMissingType(): string;
    fn withLine(_: auto, val: usize): &mut KnownTypeNamesRule;
    fn getLine(): usize;
    fn reset(_: auto);
    fn eql(other: KnownTypeNamesRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DefaultValuesTypeRule {
    checked_vars: usize,
    mismatches: usize,
    var_name: string,
    expected_type: string,
    fn init(): DefaultValuesTypeRule;
    fn withCheckedVars(_: auto, val: usize): &mut DefaultValuesTypeRule;
    fn getCheckedVars(): usize;
    fn withMismatches(_: auto, val: usize): &mut DefaultValuesTypeRule;
    fn getMismatches(): usize;
    fn withVarName(_: auto, val: string): &mut DefaultValuesTypeRule;
    fn getVarName(): string;
    fn withExpectedType(_: auto, val: string): &mut DefaultValuesTypeRule;
    fn getExpectedType(): string;
    fn reset(_: auto);
    fn eql(other: DefaultValuesTypeRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FragmentsOnCompositeRule {
    checked_frags: usize,
    invalid_targets: usize,
    type_name: string,
    frag_name: string,
    fn init(): FragmentsOnCompositeRule;
    fn withCheckedFrags(_: auto, val: usize): &mut FragmentsOnCompositeRule;
    fn getCheckedFrags(): usize;
    fn withInvalidTargets(_: auto, val: usize): &mut FragmentsOnCompositeRule;
    fn getInvalidTargets(): usize;
    fn withTypeName(_: auto, val: string): &mut FragmentsOnCompositeRule;
    fn getTypeName(): string;
    fn withFragName(_: auto, val: string): &mut FragmentsOnCompositeRule;
    fn getFragName(): string;
    fn reset(_: auto);
    fn eql(other: FragmentsOnCompositeRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KnownArgNamesRule {
    checked_args: usize,
    unknown_args: usize,
    arg_name: string,
    parent_field: string,
    fn init(): KnownArgNamesRule;
    fn withCheckedArgs(_: auto, val: usize): &mut KnownArgNamesRule;
    fn getCheckedArgs(): usize;
    fn withUnknownArgs(_: auto, val: usize): &mut KnownArgNamesRule;
    fn getUnknownArgs(): usize;
    fn withArgName(_: auto, val: string): &mut KnownArgNamesRule;
    fn getArgName(): string;
    fn withParentField(_: auto, val: string): &mut KnownArgNamesRule;
    fn getParentField(): string;
    fn reset(_: auto);
    fn eql(other: KnownArgNamesRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KnownDirectivesRule {
    checked_dirs: usize,
    unknown_dirs: usize,
    invalid_locations: usize,
    directive_name: string,
    fn init(): KnownDirectivesRule;
    fn withCheckedDirs(_: auto, val: usize): &mut KnownDirectivesRule;
    fn getCheckedDirs(): usize;
    fn withUnknownDirs(_: auto, val: usize): &mut KnownDirectivesRule;
    fn getUnknownDirs(): usize;
    fn withInvalidLocations(_: auto, val: usize): &mut KnownDirectivesRule;
    fn getInvalidLocations(): usize;
    fn withDirectiveName(_: auto, val: string): &mut KnownDirectivesRule;
    fn getDirectiveName(): string;
    fn reset(_: auto);
    fn eql(other: KnownDirectivesRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class NoUndefinedVarsRule {
    checked_usages: usize,
    undefined_count: usize,
    var_name: string,
    op_name: string,
    fn init(): NoUndefinedVarsRule;
    fn withCheckedUsages(_: auto, val: usize): &mut NoUndefinedVarsRule;
    fn getCheckedUsages(): usize;
    fn withUndefinedCount(_: auto, val: usize): &mut NoUndefinedVarsRule;
    fn getUndefinedCount(): usize;
    fn withVarName(_: auto, val: string): &mut NoUndefinedVarsRule;
    fn getVarName(): string;
    fn withOpName(_: auto, val: string): &mut NoUndefinedVarsRule;
    fn getOpName(): string;
    fn reset(_: auto);
    fn eql(other: NoUndefinedVarsRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class NoUnusedVarsRule {
    defined_vars: usize,
    used_vars: usize,
    unused_var: string,
    op_name: string,
    fn init(): NoUnusedVarsRule;
    fn withDefinedVars(_: auto, val: usize): &mut NoUnusedVarsRule;
    fn getDefinedVars(): usize;
    fn withUsedVars(_: auto, val: usize): &mut NoUnusedVarsRule;
    fn getUsedVars(): usize;
    fn withUnusedVar(_: auto, val: string): &mut NoUnusedVarsRule;
    fn getUnusedVar(): string;
    fn withOpName(_: auto, val: string): &mut NoUnusedVarsRule;
    fn getOpName(): string;
    fn reset(_: auto);
    fn eql(other: NoUnusedVarsRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SingleFieldSubRule {
    subscription_fields: usize,
    violations: usize,
    op_name: string,
    valid: bool,
    fn init(): SingleFieldSubRule;
    fn withSubscriptionFields(_: auto, val: usize): &mut SingleFieldSubRule;
    fn getSubscriptionFields(): usize;
    fn withViolations(_: auto, val: usize): &mut SingleFieldSubRule;
    fn getViolations(): usize;
    fn withOpName(_: auto, val: string): &mut SingleFieldSubRule;
    fn getOpName(): string;
    fn withValid(_: auto, val: bool): &mut SingleFieldSubRule;
    fn getValid(): bool;
    fn reset(_: auto);
    fn eql(other: SingleFieldSubRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class OneOfInputObjectRule {
    checked_inputs: usize,
    violations: usize,
    type_name: string,
    provided_count: usize,
    fn init(): OneOfInputObjectRule;
    fn withCheckedInputs(_: auto, val: usize): &mut OneOfInputObjectRule;
    fn getCheckedInputs(): usize;
    fn withViolations(_: auto, val: usize): &mut OneOfInputObjectRule;
    fn getViolations(): usize;
    fn withTypeName(_: auto, val: string): &mut OneOfInputObjectRule;
    fn getTypeName(): string;
    fn withProvidedCount(_: auto, val: usize): &mut OneOfInputObjectRule;
    fn getProvidedCount(): usize;
    fn reset(_: auto);
    fn eql(other: OneOfInputObjectRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IntrospectionSchema {
    description: string,
    query_type_name: string,
    mutation_type_name: string,
    subscription_type_name: string,
    type_count: usize,
    directive_count: usize,
    fn init(): IntrospectionSchema;
    fn withDescription(_: auto, val: string): &mut IntrospectionSchema;
    fn getDescription(): string;
    fn withQueryTypeName(_: auto, val: string): &mut IntrospectionSchema;
    fn getQueryTypeName(): string;
    fn withMutationTypeName(_: auto, val: string): &mut IntrospectionSchema;
    fn getMutationTypeName(): string;
    fn withSubscriptionTypeName(_: auto, val: string): &mut IntrospectionSchema;
    fn getSubscriptionTypeName(): string;
    fn withTypeCount(_: auto, val: usize): &mut IntrospectionSchema;
    fn getTypeCount(): usize;
    fn withDirectiveCount(_: auto, val: usize): &mut IntrospectionSchema;
    fn getDirectiveCount(): usize;
    fn reset(_: auto);
    fn eql(other: IntrospectionSchema): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IntrospectionType {
    kind: string,
    name: string,
    description: string,
    specified_by_url: string,
    is_one_of: bool,
    field_count: usize,
    fn init(): IntrospectionType;
    fn withKind(_: auto, val: string): &mut IntrospectionType;
    fn getKind(): string;
    fn withName(_: auto, val: string): &mut IntrospectionType;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut IntrospectionType;
    fn getDescription(): string;
    fn withSpecifiedByUrl(_: auto, val: string): &mut IntrospectionType;
    fn getSpecifiedByUrl(): string;
    fn withIsOneOf(_: auto, val: bool): &mut IntrospectionType;
    fn getIsOneOf(): bool;
    fn withFieldCount(_: auto, val: usize): &mut IntrospectionType;
    fn getFieldCount(): usize;
    fn reset(_: auto);
    fn eql(other: IntrospectionType): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IntrospectionField {
    name: string,
    description: string,
    type_name: string,
    is_deprecated: bool,
    deprecation_reason: string,
    arg_count: usize,
    fn init(): IntrospectionField;
    fn withName(_: auto, val: string): &mut IntrospectionField;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut IntrospectionField;
    fn getDescription(): string;
    fn withTypeName(_: auto, val: string): &mut IntrospectionField;
    fn getTypeName(): string;
    fn withIsDeprecated(_: auto, val: bool): &mut IntrospectionField;
    fn getIsDeprecated(): bool;
    fn withDeprecationReason(_: auto, val: string): &mut IntrospectionField;
    fn getDeprecationReason(): string;
    fn withArgCount(_: auto, val: usize): &mut IntrospectionField;
    fn getArgCount(): usize;
    fn reset(_: auto);
    fn eql(other: IntrospectionField): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IntrospectionInputValue {
    name: string,
    description: string,
    type_name: string,
    default_value: string,
    is_deprecated: bool,
    deprecation_reason: string,
    fn init(): IntrospectionInputValue;
    fn withName(_: auto, val: string): &mut IntrospectionInputValue;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut IntrospectionInputValue;
    fn getDescription(): string;
    fn withTypeName(_: auto, val: string): &mut IntrospectionInputValue;
    fn getTypeName(): string;
    fn withDefaultValue(_: auto, val: string): &mut IntrospectionInputValue;
    fn getDefaultValue(): string;
    fn withIsDeprecated(_: auto, val: bool): &mut IntrospectionInputValue;
    fn getIsDeprecated(): bool;
    fn withDeprecationReason(_: auto, val: string): &mut IntrospectionInputValue;
    fn getDeprecationReason(): string;
    fn reset(_: auto);
    fn eql(other: IntrospectionInputValue): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IntrospectionEnumValue {
    name: string,
    description: string,
    is_deprecated: bool,
    deprecation_reason: string,
    fn init(): IntrospectionEnumValue;
    fn withName(_: auto, val: string): &mut IntrospectionEnumValue;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut IntrospectionEnumValue;
    fn getDescription(): string;
    fn withIsDeprecated(_: auto, val: bool): &mut IntrospectionEnumValue;
    fn getIsDeprecated(): bool;
    fn withDeprecationReason(_: auto, val: string): &mut IntrospectionEnumValue;
    fn getDeprecationReason(): string;
    fn reset(_: auto);
    fn eql(other: IntrospectionEnumValue): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IntrospectionDirective {
    name: string,
    description: string,
    is_repeatable: bool,
    arg_count: usize,
    location_mask: u32,
    fn init(): IntrospectionDirective;
    fn withName(_: auto, val: string): &mut IntrospectionDirective;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut IntrospectionDirective;
    fn getDescription(): string;
    fn withIsRepeatable(_: auto, val: bool): &mut IntrospectionDirective;
    fn getIsRepeatable(): bool;
    fn withArgCount(_: auto, val: usize): &mut IntrospectionDirective;
    fn getArgCount(): usize;
    fn withLocationMask(_: auto, val: u32): &mut IntrospectionDirective;
    fn getLocationMask(): u32;
    fn reset(_: auto);
    fn eql(other: IntrospectionDirective): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicObjectMeta {
    name: string,
    description: string,
    field_count: usize,
    interface_count: usize,
    inaccessible: bool,
    shareable: bool,
    external: bool,
    fn init(): DynamicObjectMeta;
    fn withName(_: auto, val: string): &mut DynamicObjectMeta;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut DynamicObjectMeta;
    fn getDescription(): string;
    fn withFieldCount(_: auto, val: usize): &mut DynamicObjectMeta;
    fn getFieldCount(): usize;
    fn withInterfaceCount(_: auto, val: usize): &mut DynamicObjectMeta;
    fn getInterfaceCount(): usize;
    fn withInaccessible(_: auto, val: bool): &mut DynamicObjectMeta;
    fn getInaccessible(): bool;
    fn withShareable(_: auto, val: bool): &mut DynamicObjectMeta;
    fn getShareable(): bool;
    fn withExternal(_: auto, val: bool): &mut DynamicObjectMeta;
    fn getExternal(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicObjectMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicFieldMeta {
    name: string,
    type_ref: string,
    description: string,
    deprecated_reason: string,
    arg_count: usize,
    cost: usize,
    inaccessible: bool,
    fn init(): DynamicFieldMeta;
    fn withName(_: auto, val: string): &mut DynamicFieldMeta;
    fn getName(): string;
    fn withTypeRef(_: auto, val: string): &mut DynamicFieldMeta;
    fn getTypeRef(): string;
    fn withDescription(_: auto, val: string): &mut DynamicFieldMeta;
    fn getDescription(): string;
    fn withDeprecatedReason(_: auto, val: string): &mut DynamicFieldMeta;
    fn getDeprecatedReason(): string;
    fn withArgCount(_: auto, val: usize): &mut DynamicFieldMeta;
    fn getArgCount(): usize;
    fn withCost(_: auto, val: usize): &mut DynamicFieldMeta;
    fn getCost(): usize;
    fn withInaccessible(_: auto, val: bool): &mut DynamicFieldMeta;
    fn getInaccessible(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicFieldMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicInputValueMeta {
    name: string,
    type_ref: string,
    description: string,
    default_value: string,
    inaccessible: bool,
    secret: bool,
    fn init(): DynamicInputValueMeta;
    fn withName(_: auto, val: string): &mut DynamicInputValueMeta;
    fn getName(): string;
    fn withTypeRef(_: auto, val: string): &mut DynamicInputValueMeta;
    fn getTypeRef(): string;
    fn withDescription(_: auto, val: string): &mut DynamicInputValueMeta;
    fn getDescription(): string;
    fn withDefaultValue(_: auto, val: string): &mut DynamicInputValueMeta;
    fn getDefaultValue(): string;
    fn withInaccessible(_: auto, val: bool): &mut DynamicInputValueMeta;
    fn getInaccessible(): bool;
    fn withSecret(_: auto, val: bool): &mut DynamicInputValueMeta;
    fn getSecret(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicInputValueMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicInterfaceMeta {
    name: string,
    description: string,
    field_count: usize,
    implementor_count: usize,
    inaccessible: bool,
    fn init(): DynamicInterfaceMeta;
    fn withName(_: auto, val: string): &mut DynamicInterfaceMeta;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut DynamicInterfaceMeta;
    fn getDescription(): string;
    fn withFieldCount(_: auto, val: usize): &mut DynamicInterfaceMeta;
    fn getFieldCount(): usize;
    fn withImplementorCount(_: auto, val: usize): &mut DynamicInterfaceMeta;
    fn getImplementorCount(): usize;
    fn withInaccessible(_: auto, val: bool): &mut DynamicInterfaceMeta;
    fn getInaccessible(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicInterfaceMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicUnionMeta {
    name: string,
    description: string,
    member_count: usize,
    inaccessible: bool,
    fn init(): DynamicUnionMeta;
    fn withName(_: auto, val: string): &mut DynamicUnionMeta;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut DynamicUnionMeta;
    fn getDescription(): string;
    fn withMemberCount(_: auto, val: usize): &mut DynamicUnionMeta;
    fn getMemberCount(): usize;
    fn withInaccessible(_: auto, val: bool): &mut DynamicUnionMeta;
    fn getInaccessible(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicUnionMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicEnumMeta {
    name: string,
    description: string,
    item_count: usize,
    inaccessible: bool,
    fn init(): DynamicEnumMeta;
    fn withName(_: auto, val: string): &mut DynamicEnumMeta;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut DynamicEnumMeta;
    fn getDescription(): string;
    fn withItemCount(_: auto, val: usize): &mut DynamicEnumMeta;
    fn getItemCount(): usize;
    fn withInaccessible(_: auto, val: bool): &mut DynamicEnumMeta;
    fn getInaccessible(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicEnumMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicInputObjectMeta {
    name: string,
    description: string,
    field_count: usize,
    oneof: bool,
    inaccessible: bool,
    fn init(): DynamicInputObjectMeta;
    fn withName(_: auto, val: string): &mut DynamicInputObjectMeta;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut DynamicInputObjectMeta;
    fn getDescription(): string;
    fn withFieldCount(_: auto, val: usize): &mut DynamicInputObjectMeta;
    fn getFieldCount(): usize;
    fn withOneof(_: auto, val: bool): &mut DynamicInputObjectMeta;
    fn getOneof(): bool;
    fn withInaccessible(_: auto, val: bool): &mut DynamicInputObjectMeta;
    fn getInaccessible(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicInputObjectMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicScalarMeta {
    name: string,
    description: string,
    specified_by_url: string,
    inaccessible: bool,
    fn init(): DynamicScalarMeta;
    fn withName(_: auto, val: string): &mut DynamicScalarMeta;
    fn getName(): string;
    fn withDescription(_: auto, val: string): &mut DynamicScalarMeta;
    fn getDescription(): string;
    fn withSpecifiedByUrl(_: auto, val: string): &mut DynamicScalarMeta;
    fn getSpecifiedByUrl(): string;
    fn withInaccessible(_: auto, val: bool): &mut DynamicScalarMeta;
    fn getInaccessible(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicScalarMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynamicSchemaConfig {
    query_type: string,
    mutation_type: string,
    subscription_type: string,
    enable_federation: bool,
    max_depth: usize,
    max_complexity: usize,
    disable_introspection: bool,
    fn init(): DynamicSchemaConfig;
    fn withQueryType(_: auto, val: string): &mut DynamicSchemaConfig;
    fn getQueryType(): string;
    fn withMutationType(_: auto, val: string): &mut DynamicSchemaConfig;
    fn getMutationType(): string;
    fn withSubscriptionType(_: auto, val: string): &mut DynamicSchemaConfig;
    fn getSubscriptionType(): string;
    fn withEnableFederation(_: auto, val: bool): &mut DynamicSchemaConfig;
    fn getEnableFederation(): bool;
    fn withMaxDepth(_: auto, val: usize): &mut DynamicSchemaConfig;
    fn getMaxDepth(): usize;
    fn withMaxComplexity(_: auto, val: usize): &mut DynamicSchemaConfig;
    fn getMaxComplexity(): usize;
    fn withDisableIntrospection(_: auto, val: bool): &mut DynamicSchemaConfig;
    fn getDisableIntrospection(): bool;
    fn reset(_: auto);
    fn eql(other: DynamicSchemaConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ApolloTracingConfig {
    enabled: bool,
    version: u32,
    start_time_ns: i64,
    end_time_ns: i64,
    duration_ns: u64,
    fn init(): ApolloTracingConfig;
    fn withEnabled(_: auto, val: bool): &mut ApolloTracingConfig;
    fn getEnabled(): bool;
    fn withVersion(_: auto, val: u32): &mut ApolloTracingConfig;
    fn getVersion(): u32;
    fn withStartTimeNs(_: auto, val: i64): &mut ApolloTracingConfig;
    fn getStartTimeNs(): i64;
    fn withEndTimeNs(_: auto, val: i64): &mut ApolloTracingConfig;
    fn getEndTimeNs(): i64;
    fn withDurationNs(_: auto, val: u64): &mut ApolloTracingConfig;
    fn getDurationNs(): u64;
    fn reset(_: auto);
    fn eql(other: ApolloTracingConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ApolloTracingStep {
    phase: string,
    start_offset_ns: u64,
    duration_ns: u64,
    fn init(): ApolloTracingStep;
    fn withPhase(_: auto, val: string): &mut ApolloTracingStep;
    fn getPhase(): string;
    fn withStartOffsetNs(_: auto, val: u64): &mut ApolloTracingStep;
    fn getStartOffsetNs(): u64;
    fn withDurationNs(_: auto, val: u64): &mut ApolloTracingStep;
    fn getDurationNs(): u64;
    fn reset(_: auto);
    fn eql(other: ApolloTracingStep): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ApolloTracingResolver {
    path: string,
    parent_type: string,
    field_name: string,
    return_type: string,
    start_offset_ns: u64,
    duration_ns: u64,
    fn init(): ApolloTracingResolver;
    fn withPath(_: auto, val: string): &mut ApolloTracingResolver;
    fn getPath(): string;
    fn withParentType(_: auto, val: string): &mut ApolloTracingResolver;
    fn getParentType(): string;
    fn withFieldName(_: auto, val: string): &mut ApolloTracingResolver;
    fn getFieldName(): string;
    fn withReturnType(_: auto, val: string): &mut ApolloTracingResolver;
    fn getReturnType(): string;
    fn withStartOffsetNs(_: auto, val: u64): &mut ApolloTracingResolver;
    fn getStartOffsetNs(): u64;
    fn withDurationNs(_: auto, val: u64): &mut ApolloTracingResolver;
    fn getDurationNs(): u64;
    fn reset(_: auto);
    fn eql(other: ApolloTracingResolver): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ApqConfig {
    enabled: bool,
    version: u32,
    cache_capacity: usize,
    hits: u64,
    misses: u64,
    fn init(): ApqConfig;
    fn withEnabled(_: auto, val: bool): &mut ApqConfig;
    fn getEnabled(): bool;
    fn withVersion(_: auto, val: u32): &mut ApqConfig;
    fn getVersion(): u32;
    fn withCacheCapacity(_: auto, val: usize): &mut ApqConfig;
    fn getCacheCapacity(): usize;
    fn withHits(_: auto, val: u64): &mut ApqConfig;
    fn getHits(): u64;
    fn withMisses(_: auto, val: u64): &mut ApqConfig;
    fn getMisses(): u64;
    fn reset(_: auto);
    fn eql(other: ApqConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ApqRequestMeta {
    version: u32,
    sha256_hash: string,
    has_query: bool,
    cache_hit: bool,
    fn init(): ApqRequestMeta;
    fn withVersion(_: auto, val: u32): &mut ApqRequestMeta;
    fn getVersion(): u32;
    fn withSha256Hash(_: auto, val: string): &mut ApqRequestMeta;
    fn getSha256Hash(): string;
    fn withHasQuery(_: auto, val: bool): &mut ApqRequestMeta;
    fn getHasQuery(): bool;
    fn withCacheHit(_: auto, val: bool): &mut ApqRequestMeta;
    fn getCacheHit(): bool;
    fn reset(_: auto);
    fn eql(other: ApqRequestMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AnalyzerExtensionOutput {
    complexity: usize,
    depth: usize,
    directives: usize,
    fields_visited: usize,
    fn init(): AnalyzerExtensionOutput;
    fn withComplexity(_: auto, val: usize): &mut AnalyzerExtensionOutput;
    fn getComplexity(): usize;
    fn withDepth(_: auto, val: usize): &mut AnalyzerExtensionOutput;
    fn getDepth(): usize;
    fn withDirectives(_: auto, val: usize): &mut AnalyzerExtensionOutput;
    fn getDirectives(): usize;
    fn withFieldsVisited(_: auto, val: usize): &mut AnalyzerExtensionOutput;
    fn getFieldsVisited(): usize;
    fn reset(_: auto);
    fn eql(other: AnalyzerExtensionOutput): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class LoggerExtensionConfig {
    log_queries: bool,
    log_variables: bool,
    log_errors: bool,
    log_timings: bool,
    fn init(): LoggerExtensionConfig;
    fn withLogQueries(_: auto, val: bool): &mut LoggerExtensionConfig;
    fn getLogQueries(): bool;
    fn withLogVariables(_: auto, val: bool): &mut LoggerExtensionConfig;
    fn getLogVariables(): bool;
    fn withLogErrors(_: auto, val: bool): &mut LoggerExtensionConfig;
    fn getLogErrors(): bool;
    fn withLogTimings(_: auto, val: bool): &mut LoggerExtensionConfig;
    fn getLogTimings(): bool;
    fn reset(_: auto);
    fn eql(other: LoggerExtensionConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class HttpGraphQLRequestMeta {
    method: string,
    content_type: string,
    query_len: usize,
    operation_name: string,
    has_variables: bool,
    is_batch: bool,
    fn init(): HttpGraphQLRequestMeta;
    fn withMethod(_: auto, val: string): &mut HttpGraphQLRequestMeta;
    fn getMethod(): string;
    fn withContentType(_: auto, val: string): &mut HttpGraphQLRequestMeta;
    fn getContentType(): string;
    fn withQueryLen(_: auto, val: usize): &mut HttpGraphQLRequestMeta;
    fn getQueryLen(): usize;
    fn withOperationName(_: auto, val: string): &mut HttpGraphQLRequestMeta;
    fn getOperationName(): string;
    fn withHasVariables(_: auto, val: bool): &mut HttpGraphQLRequestMeta;
    fn getHasVariables(): bool;
    fn withIsBatch(_: auto, val: bool): &mut HttpGraphQLRequestMeta;
    fn getIsBatch(): bool;
    fn reset(_: auto);
    fn eql(other: HttpGraphQLRequestMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class HttpGraphQLResponseMeta {
    status_code: u16,
    content_type: string,
    body_len: usize,
    error_count: usize,
    cache_max_age: u64,
    fn init(): HttpGraphQLResponseMeta;
    fn withStatusCode(_: auto, val: u16): &mut HttpGraphQLResponseMeta;
    fn getStatusCode(): u16;
    fn withContentType(_: auto, val: string): &mut HttpGraphQLResponseMeta;
    fn getContentType(): string;
    fn withBodyLen(_: auto, val: usize): &mut HttpGraphQLResponseMeta;
    fn getBodyLen(): usize;
    fn withErrorCount(_: auto, val: usize): &mut HttpGraphQLResponseMeta;
    fn getErrorCount(): usize;
    fn withCacheMaxAge(_: auto, val: u64): &mut HttpGraphQLResponseMeta;
    fn getCacheMaxAge(): u64;
    fn reset(_: auto);
    fn eql(other: HttpGraphQLResponseMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class MultipartOptionsDto {
    max_file_size: usize,
    max_num_files: usize,
    max_payload_size: usize,
    fn init(): MultipartOptionsDto;
    fn withMaxFileSize(_: auto, val: usize): &mut MultipartOptionsDto;
    fn getMaxFileSize(): usize;
    fn withMaxNumFiles(_: auto, val: usize): &mut MultipartOptionsDto;
    fn getMaxNumFiles(): usize;
    fn withMaxPayloadSize(_: auto, val: usize): &mut MultipartOptionsDto;
    fn getMaxPayloadSize(): usize;
    fn reset(_: auto);
    fn eql(other: MultipartOptionsDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class UploadFileMeta {
    filename: string,
    content_type: string,
    size: usize,
    field_path: string,
    fn init(): UploadFileMeta;
    fn withFilename(_: auto, val: string): &mut UploadFileMeta;
    fn getFilename(): string;
    fn withContentType(_: auto, val: string): &mut UploadFileMeta;
    fn getContentType(): string;
    fn withSize(_: auto, val: usize): &mut UploadFileMeta;
    fn getSize(): usize;
    fn withFieldPath(_: auto, val: string): &mut UploadFileMeta;
    fn getFieldPath(): string;
    fn reset(_: auto);
    fn eql(other: UploadFileMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class GraphiQLConfigDto {
    endpoint: string,
    subscription_endpoint: string,
    title: string,
    credentials: string,
    version: string,
    fn init(): GraphiQLConfigDto;
    fn withEndpoint(_: auto, val: string): &mut GraphiQLConfigDto;
    fn getEndpoint(): string;
    fn withSubscriptionEndpoint(_: auto, val: string): &mut GraphiQLConfigDto;
    fn getSubscriptionEndpoint(): string;
    fn withTitle(_: auto, val: string): &mut GraphiQLConfigDto;
    fn getTitle(): string;
    fn withCredentials(_: auto, val: string): &mut GraphiQLConfigDto;
    fn getCredentials(): string;
    fn withVersion(_: auto, val: string): &mut GraphiQLConfigDto;
    fn getVersion(): string;
    fn reset(_: auto);
    fn eql(other: GraphiQLConfigDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PlaygroundConfigDto {
    endpoint: string,
    subscription_endpoint: string,
    title: string,
    polling_interval_ms: u64,
    fn init(): PlaygroundConfigDto;
    fn withEndpoint(_: auto, val: string): &mut PlaygroundConfigDto;
    fn getEndpoint(): string;
    fn withSubscriptionEndpoint(_: auto, val: string): &mut PlaygroundConfigDto;
    fn getSubscriptionEndpoint(): string;
    fn withTitle(_: auto, val: string): &mut PlaygroundConfigDto;
    fn getTitle(): string;
    fn withPollingIntervalMs(_: auto, val: u64): &mut PlaygroundConfigDto;
    fn getPollingIntervalMs(): u64;
    fn reset(_: auto);
    fn eql(other: PlaygroundConfigDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AltairConfigDto {
    endpoint: string,
    subscription_endpoint: string,
    title: string,
    initial_query: string,
    fn init(): AltairConfigDto;
    fn withEndpoint(_: auto, val: string): &mut AltairConfigDto;
    fn getEndpoint(): string;
    fn withSubscriptionEndpoint(_: auto, val: string): &mut AltairConfigDto;
    fn getSubscriptionEndpoint(): string;
    fn withTitle(_: auto, val: string): &mut AltairConfigDto;
    fn getTitle(): string;
    fn withInitialQuery(_: auto, val: string): &mut AltairConfigDto;
    fn getInitialQuery(): string;
    fn reset(_: auto);
    fn eql(other: AltairConfigDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FederationServiceMeta {
    version: string,
    subgraph_name: string,
    sdl_bytes: usize,
    entity_count: usize,
    fn init(): FederationServiceMeta;
    fn withVersion(_: auto, val: string): &mut FederationServiceMeta;
    fn getVersion(): string;
    fn withSubgraphName(_: auto, val: string): &mut FederationServiceMeta;
    fn getSubgraphName(): string;
    fn withSdlBytes(_: auto, val: usize): &mut FederationServiceMeta;
    fn getSdlBytes(): usize;
    fn withEntityCount(_: auto, val: usize): &mut FederationServiceMeta;
    fn getEntityCount(): usize;
    fn reset(_: auto);
    fn eql(other: FederationServiceMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class EntityKeySpec {
    type_name: string,
    fields: string,
    resolvable: bool,
    fn init(): EntityKeySpec;
    fn withTypeName(_: auto, val: string): &mut EntityKeySpec;
    fn getTypeName(): string;
    fn withFields(_: auto, val: string): &mut EntityKeySpec;
    fn getFields(): string;
    fn withResolvable(_: auto, val: bool): &mut EntityKeySpec;
    fn getResolvable(): bool;
    fn reset(_: auto);
    fn eql(other: EntityKeySpec): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class EntityRepresentationDto {
    typename: string,
    key_field: string,
    key_value: string,
    resolved: bool,
    fn init(): EntityRepresentationDto;
    fn withTypename(_: auto, val: string): &mut EntityRepresentationDto;
    fn getTypename(): string;
    fn withKeyField(_: auto, val: string): &mut EntityRepresentationDto;
    fn getKeyField(): string;
    fn withKeyValue(_: auto, val: string): &mut EntityRepresentationDto;
    fn getKeyValue(): string;
    fn withResolved(_: auto, val: bool): &mut EntityRepresentationDto;
    fn getResolved(): bool;
    fn reset(_: auto);
    fn eql(other: EntityRepresentationDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FederationFieldDirectives {
    external: bool,
    shareable: bool,
    inaccessible: bool,
    requires: string,
    provides: string,
    override_from: string,
    tag: string,
    fn init(): FederationFieldDirectives;
    fn withExternal(_: auto, val: bool): &mut FederationFieldDirectives;
    fn getExternal(): bool;
    fn withShareable(_: auto, val: bool): &mut FederationFieldDirectives;
    fn getShareable(): bool;
    fn withInaccessible(_: auto, val: bool): &mut FederationFieldDirectives;
    fn getInaccessible(): bool;
    fn withRequires(_: auto, val: string): &mut FederationFieldDirectives;
    fn getRequires(): string;
    fn withProvides(_: auto, val: string): &mut FederationFieldDirectives;
    fn getProvides(): string;
    fn withOverrideFrom(_: auto, val: string): &mut FederationFieldDirectives;
    fn getOverrideFrom(): string;
    fn withTag(_: auto, val: string): &mut FederationFieldDirectives;
    fn getTag(): string;
    fn reset(_: auto);
    fn eql(other: FederationFieldDirectives): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FederationLinkDirective {
    url: string,
    import_as: string,
    import_count: usize,
    fn init(): FederationLinkDirective;
    fn withUrl(_: auto, val: string): &mut FederationLinkDirective;
    fn getUrl(): string;
    fn withImportAs(_: auto, val: string): &mut FederationLinkDirective;
    fn getImportAs(): string;
    fn withImportCount(_: auto, val: usize): &mut FederationLinkDirective;
    fn getImportCount(): usize;
    fn reset(_: auto);
    fn eql(other: FederationLinkDirective): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ConnectionArgsDto {
    after: string,
    before: string,
    first: usize,
    last: usize,
    has_after: bool,
    has_before: bool,
    has_first: bool,
    has_last: bool,
    fn init(): ConnectionArgsDto;
    fn withAfter(_: auto, val: string): &mut ConnectionArgsDto;
    fn getAfter(): string;
    fn withBefore(_: auto, val: string): &mut ConnectionArgsDto;
    fn getBefore(): string;
    fn withFirst(_: auto, val: usize): &mut ConnectionArgsDto;
    fn getFirst(): usize;
    fn withLast(_: auto, val: usize): &mut ConnectionArgsDto;
    fn getLast(): usize;
    fn withHasAfter(_: auto, val: bool): &mut ConnectionArgsDto;
    fn getHasAfter(): bool;
    fn withHasBefore(_: auto, val: bool): &mut ConnectionArgsDto;
    fn getHasBefore(): bool;
    fn withHasFirst(_: auto, val: bool): &mut ConnectionArgsDto;
    fn getHasFirst(): bool;
    fn withHasLast(_: auto, val: bool): &mut ConnectionArgsDto;
    fn getHasLast(): bool;
    fn reset(_: auto);
    fn eql(other: ConnectionArgsDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PageInfoDto {
    has_previous_page: bool,
    has_next_page: bool,
    start_cursor: string,
    end_cursor: string,
    fn init(): PageInfoDto;
    fn withHasPreviousPage(_: auto, val: bool): &mut PageInfoDto;
    fn getHasPreviousPage(): bool;
    fn withHasNextPage(_: auto, val: bool): &mut PageInfoDto;
    fn getHasNextPage(): bool;
    fn withStartCursor(_: auto, val: string): &mut PageInfoDto;
    fn getStartCursor(): string;
    fn withEndCursor(_: auto, val: string): &mut PageInfoDto;
    fn getEndCursor(): string;
    fn reset(_: auto);
    fn eql(other: PageInfoDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class EdgeMetaDto {
    cursor: string,
    node_type: string,
    index: usize,
    fn init(): EdgeMetaDto;
    fn withCursor(_: auto, val: string): &mut EdgeMetaDto;
    fn getCursor(): string;
    fn withNodeType(_: auto, val: string): &mut EdgeMetaDto;
    fn getNodeType(): string;
    fn withIndex(_: auto, val: usize): &mut EdgeMetaDto;
    fn getIndex(): usize;
    fn reset(_: auto);
    fn eql(other: EdgeMetaDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ConnectionSliceWindow {
    total_count: usize,
    start_idx: usize,
    end_idx: usize,
    has_prev: bool,
    has_next: bool,
    fn init(): ConnectionSliceWindow;
    fn withTotalCount(_: auto, val: usize): &mut ConnectionSliceWindow;
    fn getTotalCount(): usize;
    fn withStartIdx(_: auto, val: usize): &mut ConnectionSliceWindow;
    fn getStartIdx(): usize;
    fn withEndIdx(_: auto, val: usize): &mut ConnectionSliceWindow;
    fn getEndIdx(): usize;
    fn withHasPrev(_: auto, val: bool): &mut ConnectionSliceWindow;
    fn getHasPrev(): bool;
    fn withHasNext(_: auto, val: bool): &mut ConnectionSliceWindow;
    fn getHasNext(): bool;
    fn reset(_: auto);
    fn eql(other: ConnectionSliceWindow): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class CursorCodecConfig {
    prefix: string,
    base64_encoded: bool,
    max_cursor_len: usize,
    fn init(): CursorCodecConfig;
    fn withPrefix(_: auto, val: string): &mut CursorCodecConfig;
    fn getPrefix(): string;
    fn withBase64Encoded(_: auto, val: bool): &mut CursorCodecConfig;
    fn getBase64Encoded(): bool;
    fn withMaxCursorLen(_: auto, val: usize): &mut CursorCodecConfig;
    fn getMaxCursorLen(): usize;
    fn reset(_: auto);
    fn eql(other: CursorCodecConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class RelayNodeIdMeta {
    type_name: string,
    local_id: string,
    global_id: string,
    fn init(): RelayNodeIdMeta;
    fn withTypeName(_: auto, val: string): &mut RelayNodeIdMeta;
    fn getTypeName(): string;
    fn withLocalId(_: auto, val: string): &mut RelayNodeIdMeta;
    fn getLocalId(): string;
    fn withGlobalId(_: auto, val: string): &mut RelayNodeIdMeta;
    fn getGlobalId(): string;
    fn reset(_: auto);
    fn eql(other: RelayNodeIdMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PaginationLimits {
    default_page_size: usize,
    max_page_size: usize,
    allow_backward: bool,
    fn init(): PaginationLimits;
    fn withDefaultPageSize(_: auto, val: usize): &mut PaginationLimits;
    fn getDefaultPageSize(): usize;
    fn withMaxPageSize(_: auto, val: usize): &mut PaginationLimits;
    fn getMaxPageSize(): usize;
    fn withAllowBackward(_: auto, val: bool): &mut PaginationLimits;
    fn getAllowBackward(): bool;
    fn reset(_: auto);
    fn eql(other: PaginationLimits): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DataLoaderConfigDto {
    max_batch_size: usize,
    delay_ms: u64,
    cache_enabled: bool,
    batching_enabled: bool,
    lru_capacity: usize,
    fn init(): DataLoaderConfigDto;
    fn withMaxBatchSize(_: auto, val: usize): &mut DataLoaderConfigDto;
    fn getMaxBatchSize(): usize;
    fn withDelayMs(_: auto, val: u64): &mut DataLoaderConfigDto;
    fn getDelayMs(): u64;
    fn withCacheEnabled(_: auto, val: bool): &mut DataLoaderConfigDto;
    fn getCacheEnabled(): bool;
    fn withBatchingEnabled(_: auto, val: bool): &mut DataLoaderConfigDto;
    fn getBatchingEnabled(): bool;
    fn withLruCapacity(_: auto, val: usize): &mut DataLoaderConfigDto;
    fn getLruCapacity(): usize;
    fn reset(_: auto);
    fn eql(other: DataLoaderConfigDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class BatchDispatchMetrics {
    batches_dispatched: u64,
    keys_loaded: u64,
    keys_deduplicated: u64,
    cache_hits: u64,
    cache_misses: u64,
    errors: u64,
    fn init(): BatchDispatchMetrics;
    fn withBatchesDispatched(_: auto, val: u64): &mut BatchDispatchMetrics;
    fn getBatchesDispatched(): u64;
    fn withKeysLoaded(_: auto, val: u64): &mut BatchDispatchMetrics;
    fn getKeysLoaded(): u64;
    fn withKeysDeduplicated(_: auto, val: u64): &mut BatchDispatchMetrics;
    fn getKeysDeduplicated(): u64;
    fn withCacheHits(_: auto, val: u64): &mut BatchDispatchMetrics;
    fn getCacheHits(): u64;
    fn withCacheMisses(_: auto, val: u64): &mut BatchDispatchMetrics;
    fn getCacheMisses(): u64;
    fn withErrors(_: auto, val: u64): &mut BatchDispatchMetrics;
    fn getErrors(): u64;
    fn reset(_: auto);
    fn eql(other: BatchDispatchMetrics): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class LruCacheStats {
    capacity: usize,
    size: usize,
    hits: u64,
    misses: u64,
    evictions: u64,
    fn init(): LruCacheStats;
    fn withCapacity(_: auto, val: usize): &mut LruCacheStats;
    fn getCapacity(): usize;
    fn withSize(_: auto, val: usize): &mut LruCacheStats;
    fn getSize(): usize;
    fn withHits(_: auto, val: u64): &mut LruCacheStats;
    fn getHits(): u64;
    fn withMisses(_: auto, val: u64): &mut LruCacheStats;
    fn getMisses(): u64;
    fn withEvictions(_: auto, val: u64): &mut LruCacheStats;
    fn getEvictions(): u64;
    fn reset(_: auto);
    fn eql(other: LruCacheStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class LoaderQueueSnapshot {
    pending_keys: usize,
    in_flight_batches: usize,
    max_queue_seen: usize,
    flushed_batches: u64,
    fn init(): LoaderQueueSnapshot;
    fn withPendingKeys(_: auto, val: usize): &mut LoaderQueueSnapshot;
    fn getPendingKeys(): usize;
    fn withInFlightBatches(_: auto, val: usize): &mut LoaderQueueSnapshot;
    fn getInFlightBatches(): usize;
    fn withMaxQueueSeen(_: auto, val: usize): &mut LoaderQueueSnapshot;
    fn getMaxQueueSeen(): usize;
    fn withFlushedBatches(_: auto, val: u64): &mut LoaderQueueSnapshot;
    fn getFlushedBatches(): u64;
    fn reset(_: auto);
    fn eql(other: LoaderQueueSnapshot): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class WsSessionConfig {
    protocol: string,
    init_timeout_ms: u64,
    keepalive_ms: u64,
    max_subscriptions: usize,
    fn init(): WsSessionConfig;
    fn withProtocol(_: auto, val: string): &mut WsSessionConfig;
    fn getProtocol(): string;
    fn withInitTimeoutMs(_: auto, val: u64): &mut WsSessionConfig;
    fn getInitTimeoutMs(): u64;
    fn withKeepaliveMs(_: auto, val: u64): &mut WsSessionConfig;
    fn getKeepaliveMs(): u64;
    fn withMaxSubscriptions(_: auto, val: usize): &mut WsSessionConfig;
    fn getMaxSubscriptions(): usize;
    fn reset(_: auto);
    fn eql(other: WsSessionConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class WsSessionState {
    initialized: bool,
    closed: bool,
    active_subs: usize,
    messages_in: u64,
    messages_out: u64,
    pings_sent: u64,
    pongs_recv: u64,
    fn init(): WsSessionState;
    fn withInitialized(_: auto, val: bool): &mut WsSessionState;
    fn getInitialized(): bool;
    fn withClosed(_: auto, val: bool): &mut WsSessionState;
    fn getClosed(): bool;
    fn withActiveSubs(_: auto, val: usize): &mut WsSessionState;
    fn getActiveSubs(): usize;
    fn withMessagesIn(_: auto, val: u64): &mut WsSessionState;
    fn getMessagesIn(): u64;
    fn withMessagesOut(_: auto, val: u64): &mut WsSessionState;
    fn getMessagesOut(): u64;
    fn withPingsSent(_: auto, val: u64): &mut WsSessionState;
    fn getPingsSent(): u64;
    fn withPongsRecv(_: auto, val: u64): &mut WsSessionState;
    fn getPongsRecv(): u64;
    fn reset(_: auto);
    fn eql(other: WsSessionState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ActiveSubscriptionMeta {
    id: string,
    operation_name: string,
    events_emitted: u64,
    errors_emitted: u64,
    completed: bool,
    fn init(): ActiveSubscriptionMeta;
    fn withId(_: auto, val: string): &mut ActiveSubscriptionMeta;
    fn getId(): string;
    fn withOperationName(_: auto, val: string): &mut ActiveSubscriptionMeta;
    fn getOperationName(): string;
    fn withEventsEmitted(_: auto, val: u64): &mut ActiveSubscriptionMeta;
    fn getEventsEmitted(): u64;
    fn withErrorsEmitted(_: auto, val: u64): &mut ActiveSubscriptionMeta;
    fn getErrorsEmitted(): u64;
    fn withCompleted(_: auto, val: bool): &mut ActiveSubscriptionMeta;
    fn getCompleted(): bool;
    fn reset(_: auto);
    fn eql(other: ActiveSubscriptionMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class WsCloseReason {
    code: u16,
    reason: string,
    protocol_error: bool,
    fn init(): WsCloseReason;
    fn withCode(_: auto, val: u16): &mut WsCloseReason;
    fn getCode(): u16;
    fn withReason(_: auto, val: string): &mut WsCloseReason;
    fn getReason(): string;
    fn withProtocolError(_: auto, val: bool): &mut WsCloseReason;
    fn getProtocolError(): bool;
    fn reset(_: auto);
    fn eql(other: WsCloseReason): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IdScalarMeta {
    raw: string,
    is_numeric: bool,
    len: usize,
    fn init(): IdScalarMeta;
    fn withRaw(_: auto, val: string): &mut IdScalarMeta;
    fn getRaw(): string;
    fn withIsNumeric(_: auto, val: bool): &mut IdScalarMeta;
    fn getIsNumeric(): bool;
    fn withLen(_: auto, val: usize): &mut IdScalarMeta;
    fn getLen(): usize;
    fn reset(_: auto);
    fn eql(other: IdScalarMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class JsonScalarMeta {
    raw_json: string,
    byte_len: usize,
    valid: bool,
    fn init(): JsonScalarMeta;
    fn withRawJson(_: auto, val: string): &mut JsonScalarMeta;
    fn getRawJson(): string;
    fn withByteLen(_: auto, val: usize): &mut JsonScalarMeta;
    fn getByteLen(): usize;
    fn withValid(_: auto, val: bool): &mut JsonScalarMeta;
    fn getValid(): bool;
    fn reset(_: auto);
    fn eql(other: JsonScalarMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class MaybeUndefinedMeta {
    is_undefined: bool,
    is_null: bool,
    is_value: bool,
    fn init(): MaybeUndefinedMeta;
    fn withIsUndefined(_: auto, val: bool): &mut MaybeUndefinedMeta;
    fn getIsUndefined(): bool;
    fn withIsNull(_: auto, val: bool): &mut MaybeUndefinedMeta;
    fn getIsNull(): bool;
    fn withIsValue(_: auto, val: bool): &mut MaybeUndefinedMeta;
    fn getIsValue(): bool;
    fn reset(_: auto);
    fn eql(other: MaybeUndefinedMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DateTimeScalarMeta {
    rfc3339: string,
    unix_secs: i64,
    nanos: u32,
    fn init(): DateTimeScalarMeta;
    fn withRfc3339(_: auto, val: string): &mut DateTimeScalarMeta;
    fn getRfc3339(): string;
    fn withUnixSecs(_: auto, val: i64): &mut DateTimeScalarMeta;
    fn getUnixSecs(): i64;
    fn withNanos(_: auto, val: u32): &mut DateTimeScalarMeta;
    fn getNanos(): u32;
    fn reset(_: auto);
    fn eql(other: DateTimeScalarMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class UuidScalarMeta {
    canonical: string,
    version: u8,
    valid: bool,
    fn init(): UuidScalarMeta;
    fn withCanonical(_: auto, val: string): &mut UuidScalarMeta;
    fn getCanonical(): string;
    fn withVersion(_: auto, val: u8): &mut UuidScalarMeta;
    fn getVersion(): u8;
    fn withValid(_: auto, val: bool): &mut UuidScalarMeta;
    fn getValid(): bool;
    fn reset(_: auto);
    fn eql(other: UuidScalarMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class MergedObjectMeta {
    name: string,
    part_count: usize,
    total_fields: usize,
    fn init(): MergedObjectMeta;
    fn withName(_: auto, val: string): &mut MergedObjectMeta;
    fn getName(): string;
    fn withPartCount(_: auto, val: usize): &mut MergedObjectMeta;
    fn getPartCount(): usize;
    fn withTotalFields(_: auto, val: usize): &mut MergedObjectMeta;
    fn getTotalFields(): usize;
    fn reset(_: auto);
    fn eql(other: MergedObjectMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class OneOfObjectMeta {
    name: string,
    variant_count: usize,
    active_variant: string,
    fn init(): OneOfObjectMeta;
    fn withName(_: auto, val: string): &mut OneOfObjectMeta;
    fn getName(): string;
    fn withVariantCount(_: auto, val: usize): &mut OneOfObjectMeta;
    fn getVariantCount(): usize;
    fn withActiveVariant(_: auto, val: string): &mut OneOfObjectMeta;
    fn getActiveVariant(): string;
    fn reset(_: auto);
    fn eql(other: OneOfObjectMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ContextSelectionMeta {
    field_name: string,
    alias: string,
    parent_type: string,
    return_type: string,
    depth: usize,
    has_subselections: bool,
    fn init(): ContextSelectionMeta;
    fn withFieldName(_: auto, val: string): &mut ContextSelectionMeta;
    fn getFieldName(): string;
    fn withAlias(_: auto, val: string): &mut ContextSelectionMeta;
    fn getAlias(): string;
    fn withParentType(_: auto, val: string): &mut ContextSelectionMeta;
    fn getParentType(): string;
    fn withReturnType(_: auto, val: string): &mut ContextSelectionMeta;
    fn getReturnType(): string;
    fn withDepth(_: auto, val: usize): &mut ContextSelectionMeta;
    fn getDepth(): usize;
    fn withHasSubselections(_: auto, val: bool): &mut ContextSelectionMeta;
    fn getHasSubselections(): bool;
    fn reset(_: auto);
    fn eql(other: ContextSelectionMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class LookAheadQueryResult {
    target_field: string,
    found: bool,
    depth: usize,
    arg_count: usize,
    fn init(): LookAheadQueryResult;
    fn withTargetField(_: auto, val: string): &mut LookAheadQueryResult;
    fn getTargetField(): string;
    fn withFound(_: auto, val: bool): &mut LookAheadQueryResult;
    fn getFound(): bool;
    fn withDepth(_: auto, val: usize): &mut LookAheadQueryResult;
    fn getDepth(): usize;
    fn withArgCount(_: auto, val: usize): &mut LookAheadQueryResult;
    fn getArgCount(): usize;
    fn reset(_: auto);
    fn eql(other: LookAheadQueryResult): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class GuardEvaluationMeta {
    guard_name: string,
    field_name: string,
    allowed: bool,
    reason: string,
    fn init(): GuardEvaluationMeta;
    fn withGuardName(_: auto, val: string): &mut GuardEvaluationMeta;
    fn getGuardName(): string;
    fn withFieldName(_: auto, val: string): &mut GuardEvaluationMeta;
    fn getFieldName(): string;
    fn withAllowed(_: auto, val: bool): &mut GuardEvaluationMeta;
    fn getAllowed(): bool;
    fn withReason(_: auto, val: string): &mut GuardEvaluationMeta;
    fn getReason(): string;
    fn reset(_: auto);
    fn eql(other: GuardEvaluationMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class CustomDirectiveMeta {
    name: string,
    arg_count: usize,
    executed: bool,
    skipped_field: bool,
    fn init(): CustomDirectiveMeta;
    fn withName(_: auto, val: string): &mut CustomDirectiveMeta;
    fn getName(): string;
    fn withArgCount(_: auto, val: usize): &mut CustomDirectiveMeta;
    fn getArgCount(): usize;
    fn withExecuted(_: auto, val: bool): &mut CustomDirectiveMeta;
    fn getExecuted(): bool;
    fn withSkippedField(_: auto, val: bool): &mut CustomDirectiveMeta;
    fn getSkippedField(): bool;
    fn reset(_: auto);
    fn eql(other: CustomDirectiveMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class QueryPathSnapshot {
    depth: usize,
    formatted_path: string,
    current_segment: string,
    fn init(): QueryPathSnapshot;
    fn withDepth(_: auto, val: usize): &mut QueryPathSnapshot;
    fn getDepth(): usize;
    fn withFormattedPath(_: auto, val: string): &mut QueryPathSnapshot;
    fn getFormattedPath(): string;
    fn withCurrentSegment(_: auto, val: string): &mut QueryPathSnapshot;
    fn getCurrentSegment(): string;
    fn reset(_: auto);
    fn eql(other: QueryPathSnapshot): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SdlExportOptionsDto {
    sorted_fields: bool,
    sorted_arguments: bool,
    sorted_enum_items: bool,
    federation: bool,
    prefer_single_line_descriptions: bool,
    include_specified_by: bool,
    fn init(): SdlExportOptionsDto;
    fn withSortedFields(_: auto, val: bool): &mut SdlExportOptionsDto;
    fn getSortedFields(): bool;
    fn withSortedArguments(_: auto, val: bool): &mut SdlExportOptionsDto;
    fn getSortedArguments(): bool;
    fn withSortedEnumItems(_: auto, val: bool): &mut SdlExportOptionsDto;
    fn getSortedEnumItems(): bool;
    fn withFederation(_: auto, val: bool): &mut SdlExportOptionsDto;
    fn getFederation(): bool;
    fn withPreferSingleLineDescriptions(_: auto, val: bool): &mut SdlExportOptionsDto;
    fn getPreferSingleLineDescriptions(): bool;
    fn withIncludeSpecifiedBy(_: auto, val: bool): &mut SdlExportOptionsDto;
    fn getIncludeSpecifiedBy(): bool;
    fn reset(_: auto);
    fn eql(other: SdlExportOptionsDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SchemaBuilderConfigDto {
    max_depth: usize,
    max_complexity: usize,
    max_directives: usize,
    enable_federation: bool,
    enable_subscription_in_federation: bool,
    disable_introspection: bool,
    disable_suggestions: bool,
    validation_mode_fast: bool,
    fn init(): SchemaBuilderConfigDto;
    fn withMaxDepth(_: auto, val: usize): &mut SchemaBuilderConfigDto;
    fn getMaxDepth(): usize;
    fn withMaxComplexity(_: auto, val: usize): &mut SchemaBuilderConfigDto;
    fn getMaxComplexity(): usize;
    fn withMaxDirectives(_: auto, val: usize): &mut SchemaBuilderConfigDto;
    fn getMaxDirectives(): usize;
    fn withEnableFederation(_: auto, val: bool): &mut SchemaBuilderConfigDto;
    fn getEnableFederation(): bool;
    fn withEnableSubscriptionInFederation(_: auto, val: bool): &mut SchemaBuilderConfigDto;
    fn getEnableSubscriptionInFederation(): bool;
    fn withDisableIntrospection(_: auto, val: bool): &mut SchemaBuilderConfigDto;
    fn getDisableIntrospection(): bool;
    fn withDisableSuggestions(_: auto, val: bool): &mut SchemaBuilderConfigDto;
    fn getDisableSuggestions(): bool;
    fn withValidationModeFast(_: auto, val: bool): &mut SchemaBuilderConfigDto;
    fn getValidationModeFast(): bool;
    fn reset(_: auto);
    fn eql(other: SchemaBuilderConfigDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DeprecationRecord {
    type_name: string,
    member_name: string,
    reason: string,
    is_deprecated: bool,
    fn init(): DeprecationRecord;
    fn withTypeName(_: auto, val: string): &mut DeprecationRecord;
    fn getTypeName(): string;
    fn withMemberName(_: auto, val: string): &mut DeprecationRecord;
    fn getMemberName(): string;
    fn withReason(_: auto, val: string): &mut DeprecationRecord;
    fn getReason(): string;
    fn withIsDeprecated(_: auto, val: bool): &mut DeprecationRecord;
    fn getIsDeprecated(): bool;
    fn reset(_: auto);
    fn eql(other: DeprecationRecord): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class TypeUsageStats {
    type_name: string,
    referenced_by_fields: usize,
    referenced_by_args: usize,
    reachable: bool,
    fn init(): TypeUsageStats;
    fn withTypeName(_: auto, val: string): &mut TypeUsageStats;
    fn getTypeName(): string;
    fn withReferencedByFields(_: auto, val: usize): &mut TypeUsageStats;
    fn getReferencedByFields(): usize;
    fn withReferencedByArgs(_: auto, val: usize): &mut TypeUsageStats;
    fn getReferencedByArgs(): usize;
    fn withReachable(_: auto, val: bool): &mut TypeUsageStats;
    fn getReachable(): bool;
    fn reset(_: auto);
    fn eql(other: TypeUsageStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SchemaDiffEntry {
    change_kind: string,
    path: string,
    breaking: bool,
    description: string,
    fn init(): SchemaDiffEntry;
    fn withChangeKind(_: auto, val: string): &mut SchemaDiffEntry;
    fn getChangeKind(): string;
    fn withPath(_: auto, val: string): &mut SchemaDiffEntry;
    fn getPath(): string;
    fn withBreaking(_: auto, val: bool): &mut SchemaDiffEntry;
    fn getBreaking(): bool;
    fn withDescription(_: auto, val: string): &mut SchemaDiffEntry;
    fn getDescription(): string;
    fn reset(_: auto);
    fn eql(other: SchemaDiffEntry): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ExecutableDocStats {
    operations: usize,
    fragments: usize,
    total_fields: usize,
    max_depth: usize,
    variables: usize,
    fn init(): ExecutableDocStats;
    fn withOperations(_: auto, val: usize): &mut ExecutableDocStats;
    fn getOperations(): usize;
    fn withFragments(_: auto, val: usize): &mut ExecutableDocStats;
    fn getFragments(): usize;
    fn withTotalFields(_: auto, val: usize): &mut ExecutableDocStats;
    fn getTotalFields(): usize;
    fn withMaxDepth(_: auto, val: usize): &mut ExecutableDocStats;
    fn getMaxDepth(): usize;
    fn withVariables(_: auto, val: usize): &mut ExecutableDocStats;
    fn getVariables(): usize;
    fn reset(_: auto);
    fn eql(other: ExecutableDocStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class LexerTokenMeta {
    kind: string,
    lexeme: string,
    line: usize,
    column: usize,
    byte_start: usize,
    byte_end: usize,
    fn init(): LexerTokenMeta;
    fn withKind(_: auto, val: string): &mut LexerTokenMeta;
    fn getKind(): string;
    fn withLexeme(_: auto, val: string): &mut LexerTokenMeta;
    fn getLexeme(): string;
    fn withLine(_: auto, val: usize): &mut LexerTokenMeta;
    fn getLine(): usize;
    fn withColumn(_: auto, val: usize): &mut LexerTokenMeta;
    fn getColumn(): usize;
    fn withByteStart(_: auto, val: usize): &mut LexerTokenMeta;
    fn getByteStart(): usize;
    fn withByteEnd(_: auto, val: usize): &mut LexerTokenMeta;
    fn getByteEnd(): usize;
    fn reset(_: auto);
    fn eql(other: LexerTokenMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AstSpanMeta {
    start_line: usize,
    start_col: usize,
    end_line: usize,
    end_col: usize,
    byte_len: usize,
    fn init(): AstSpanMeta;
    fn withStartLine(_: auto, val: usize): &mut AstSpanMeta;
    fn getStartLine(): usize;
    fn withStartCol(_: auto, val: usize): &mut AstSpanMeta;
    fn getStartCol(): usize;
    fn withEndLine(_: auto, val: usize): &mut AstSpanMeta;
    fn getEndLine(): usize;
    fn withEndCol(_: auto, val: usize): &mut AstSpanMeta;
    fn getEndCol(): usize;
    fn withByteLen(_: auto, val: usize): &mut AstSpanMeta;
    fn getByteLen(): usize;
    fn reset(_: auto);
    fn eql(other: AstSpanMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class BlockStringMeta {
    raw_len: usize,
    common_indent: usize,
    line_count: usize,
    trimmed_len: usize,
    fn init(): BlockStringMeta;
    fn withRawLen(_: auto, val: usize): &mut BlockStringMeta;
    fn getRawLen(): usize;
    fn withCommonIndent(_: auto, val: usize): &mut BlockStringMeta;
    fn getCommonIndent(): usize;
    fn withLineCount(_: auto, val: usize): &mut BlockStringMeta;
    fn getLineCount(): usize;
    fn withTrimmedLen(_: auto, val: usize): &mut BlockStringMeta;
    fn getTrimmedLen(): usize;
    fn reset(_: auto);
    fn eql(other: BlockStringMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class VisitorWalkStats {
    nodes_visited: usize,
    fields_visited: usize,
    fragments_visited: usize,
    directives_visited: usize,
    max_depth: usize,
    errors_found: usize,
    fn init(): VisitorWalkStats;
    fn withNodesVisited(_: auto, val: usize): &mut VisitorWalkStats;
    fn getNodesVisited(): usize;
    fn withFieldsVisited(_: auto, val: usize): &mut VisitorWalkStats;
    fn getFieldsVisited(): usize;
    fn withFragmentsVisited(_: auto, val: usize): &mut VisitorWalkStats;
    fn getFragmentsVisited(): usize;
    fn withDirectivesVisited(_: auto, val: usize): &mut VisitorWalkStats;
    fn getDirectivesVisited(): usize;
    fn withMaxDepth(_: auto, val: usize): &mut VisitorWalkStats;
    fn getMaxDepth(): usize;
    fn withErrorsFound(_: auto, val: usize): &mut VisitorWalkStats;
    fn getErrorsFound(): usize;
    fn reset(_: auto);
    fn eql(other: VisitorWalkStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ContainerResolvePlan {
    type_name: string,
    field_count: usize,
    parallel: bool,
    serial_mutation: bool,
    max_concurrency: usize,
    fn init(): ContainerResolvePlan;
    fn withTypeName(_: auto, val: string): &mut ContainerResolvePlan;
    fn getTypeName(): string;
    fn withFieldCount(_: auto, val: usize): &mut ContainerResolvePlan;
    fn getFieldCount(): usize;
    fn withParallel(_: auto, val: bool): &mut ContainerResolvePlan;
    fn getParallel(): bool;
    fn withSerialMutation(_: auto, val: bool): &mut ContainerResolvePlan;
    fn getSerialMutation(): bool;
    fn withMaxConcurrency(_: auto, val: usize): &mut ContainerResolvePlan;
    fn getMaxConcurrency(): usize;
    fn reset(_: auto);
    fn eql(other: ContainerResolvePlan): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ListResolvePlan {
    field_name: string,
    item_count: usize,
    item_non_null: bool,
    parallel_items: bool,
    null_bubbled: bool,
    fn init(): ListResolvePlan;
    fn withFieldName(_: auto, val: string): &mut ListResolvePlan;
    fn getFieldName(): string;
    fn withItemCount(_: auto, val: usize): &mut ListResolvePlan;
    fn getItemCount(): usize;
    fn withItemNonNull(_: auto, val: bool): &mut ListResolvePlan;
    fn getItemNonNull(): bool;
    fn withParallelItems(_: auto, val: bool): &mut ListResolvePlan;
    fn getParallelItems(): bool;
    fn withNullBubbled(_: auto, val: bool): &mut ListResolvePlan;
    fn getNullBubbled(): bool;
    fn reset(_: auto);
    fn eql(other: ListResolvePlan): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FieldResolveTask {
    field_name: string,
    response_key: string,
    parent_type: string,
    started_us: u64,
    duration_us: u64,
    succeeded: bool,
    fn init(): FieldResolveTask;
    fn withFieldName(_: auto, val: string): &mut FieldResolveTask;
    fn getFieldName(): string;
    fn withResponseKey(_: auto, val: string): &mut FieldResolveTask;
    fn getResponseKey(): string;
    fn withParentType(_: auto, val: string): &mut FieldResolveTask;
    fn getParentType(): string;
    fn withStartedUs(_: auto, val: u64): &mut FieldResolveTask;
    fn getStartedUs(): u64;
    fn withDurationUs(_: auto, val: u64): &mut FieldResolveTask;
    fn getDurationUs(): u64;
    fn withSucceeded(_: auto, val: bool): &mut FieldResolveTask;
    fn getSucceeded(): bool;
    fn reset(_: auto);
    fn eql(other: FieldResolveTask): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DeferPatchMeta {
    label: string,
    path: string,
    has_next: bool,
    chunk_index: usize,
    payload_bytes: usize,
    fn init(): DeferPatchMeta;
    fn withLabel(_: auto, val: string): &mut DeferPatchMeta;
    fn getLabel(): string;
    fn withPath(_: auto, val: string): &mut DeferPatchMeta;
    fn getPath(): string;
    fn withHasNext(_: auto, val: bool): &mut DeferPatchMeta;
    fn getHasNext(): bool;
    fn withChunkIndex(_: auto, val: usize): &mut DeferPatchMeta;
    fn getChunkIndex(): usize;
    fn withPayloadBytes(_: auto, val: usize): &mut DeferPatchMeta;
    fn getPayloadBytes(): usize;
    fn reset(_: auto);
    fn eql(other: DeferPatchMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class GraphiQLV2Options {
    endpoint: string,
    subscription_endpoint: string,
    title: string,
    header_editor_enabled: bool,
    should_persist_headers: bool,
    credentials: string,
    fn init(): GraphiQLV2Options;
    fn withEndpoint(_: auto, val: string): &mut GraphiQLV2Options;
    fn getEndpoint(): string;
    fn withSubscriptionEndpoint(_: auto, val: string): &mut GraphiQLV2Options;
    fn getSubscriptionEndpoint(): string;
    fn withTitle(_: auto, val: string): &mut GraphiQLV2Options;
    fn getTitle(): string;
    fn withHeaderEditorEnabled(_: auto, val: bool): &mut GraphiQLV2Options;
    fn getHeaderEditorEnabled(): bool;
    fn withShouldPersistHeaders(_: auto, val: bool): &mut GraphiQLV2Options;
    fn getShouldPersistHeaders(): bool;
    fn withCredentials(_: auto, val: string): &mut GraphiQLV2Options;
    fn getCredentials(): string;
    fn reset(_: auto);
    fn eql(other: GraphiQLV2Options): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ApolloSandboxOptions {
    endpoint: string,
    title: string,
    include_cookies: bool,
    poll_schema: bool,
    fn init(): ApolloSandboxOptions;
    fn withEndpoint(_: auto, val: string): &mut ApolloSandboxOptions;
    fn getEndpoint(): string;
    fn withTitle(_: auto, val: string): &mut ApolloSandboxOptions;
    fn getTitle(): string;
    fn withIncludeCookies(_: auto, val: bool): &mut ApolloSandboxOptions;
    fn getIncludeCookies(): bool;
    fn withPollSchema(_: auto, val: bool): &mut ApolloSandboxOptions;
    fn getPollSchema(): bool;
    fn reset(_: auto);
    fn eql(other: ApolloSandboxOptions): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AltairIdeOptions {
    endpoint: string,
    subscription_endpoint: string,
    title: string,
    initial_query: string,
    initial_variables: string,
    fn init(): AltairIdeOptions;
    fn withEndpoint(_: auto, val: string): &mut AltairIdeOptions;
    fn getEndpoint(): string;
    fn withSubscriptionEndpoint(_: auto, val: string): &mut AltairIdeOptions;
    fn getSubscriptionEndpoint(): string;
    fn withTitle(_: auto, val: string): &mut AltairIdeOptions;
    fn getTitle(): string;
    fn withInitialQuery(_: auto, val: string): &mut AltairIdeOptions;
    fn getInitialQuery(): string;
    fn withInitialVariables(_: auto, val: string): &mut AltairIdeOptions;
    fn getInitialVariables(): string;
    fn reset(_: auto);
    fn eql(other: AltairIdeOptions): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PlaygroundIdeOptions {
    endpoint: string,
    subscription_endpoint: string,
    title: string,
    theme_dark: bool,
    fn init(): PlaygroundIdeOptions;
    fn withEndpoint(_: auto, val: string): &mut PlaygroundIdeOptions;
    fn getEndpoint(): string;
    fn withSubscriptionEndpoint(_: auto, val: string): &mut PlaygroundIdeOptions;
    fn getSubscriptionEndpoint(): string;
    fn withTitle(_: auto, val: string): &mut PlaygroundIdeOptions;
    fn getTitle(): string;
    fn withThemeDark(_: auto, val: bool): &mut PlaygroundIdeOptions;
    fn getThemeDark(): bool;
    fn reset(_: auto);
    fn eql(other: PlaygroundIdeOptions): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FedAuthenticatedDir {
    target_type: string,
    target_field: string,
    required: bool,
    fn init(): FedAuthenticatedDir;
    fn withTargetType(_: auto, val: string): &mut FedAuthenticatedDir;
    fn getTargetType(): string;
    fn withTargetField(_: auto, val: string): &mut FedAuthenticatedDir;
    fn getTargetField(): string;
    fn withRequired(_: auto, val: bool): &mut FedAuthenticatedDir;
    fn getRequired(): bool;
    fn reset(_: auto);
    fn eql(other: FedAuthenticatedDir): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FedRequiresScopesDir {
    target_type: string,
    target_field: string,
    scope_expr: string,
    scope_count: usize,
    fn init(): FedRequiresScopesDir;
    fn withTargetType(_: auto, val: string): &mut FedRequiresScopesDir;
    fn getTargetType(): string;
    fn withTargetField(_: auto, val: string): &mut FedRequiresScopesDir;
    fn getTargetField(): string;
    fn withScopeExpr(_: auto, val: string): &mut FedRequiresScopesDir;
    fn getScopeExpr(): string;
    fn withScopeCount(_: auto, val: usize): &mut FedRequiresScopesDir;
    fn getScopeCount(): usize;
    fn reset(_: auto);
    fn eql(other: FedRequiresScopesDir): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FedCostDirective {
    target_name: string,
    weight: i32,
    is_type_cost: bool,
    fn init(): FedCostDirective;
    fn withTargetName(_: auto, val: string): &mut FedCostDirective;
    fn getTargetName(): string;
    fn withWeight(_: auto, val: i32): &mut FedCostDirective;
    fn getWeight(): i32;
    fn withIsTypeCost(_: auto, val: bool): &mut FedCostDirective;
    fn getIsTypeCost(): bool;
    fn reset(_: auto);
    fn eql(other: FedCostDirective): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FedListSizeDirective {
    field_name: string,
    assumed_size: usize,
    slicing_arg: string,
    require_one_slicing_arg: bool,
    fn init(): FedListSizeDirective;
    fn withFieldName(_: auto, val: string): &mut FedListSizeDirective;
    fn getFieldName(): string;
    fn withAssumedSize(_: auto, val: usize): &mut FedListSizeDirective;
    fn getAssumedSize(): usize;
    fn withSlicingArg(_: auto, val: string): &mut FedListSizeDirective;
    fn getSlicingArg(): string;
    fn withRequireOneSlicingArg(_: auto, val: bool): &mut FedListSizeDirective;
    fn getRequireOneSlicingArg(): bool;
    fn reset(_: auto);
    fn eql(other: FedListSizeDirective): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ErrorExtensionEntry {
    key: string,
    value_str: string,
    value_int: i64,
    is_numeric: bool,
    fn init(): ErrorExtensionEntry;
    fn withKey(_: auto, val: string): &mut ErrorExtensionEntry;
    fn getKey(): string;
    fn withValueStr(_: auto, val: string): &mut ErrorExtensionEntry;
    fn getValueStr(): string;
    fn withValueInt(_: auto, val: i64): &mut ErrorExtensionEntry;
    fn getValueInt(): i64;
    fn withIsNumeric(_: auto, val: bool): &mut ErrorExtensionEntry;
    fn getIsNumeric(): bool;
    fn reset(_: auto);
    fn eql(other: ErrorExtensionEntry): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ValidationErrorDetail {
    rule_name: string,
    message: string,
    line: usize,
    column: usize,
    suggestion: string,
    fn init(): ValidationErrorDetail;
    fn withRuleName(_: auto, val: string): &mut ValidationErrorDetail;
    fn getRuleName(): string;
    fn withMessage(_: auto, val: string): &mut ValidationErrorDetail;
    fn getMessage(): string;
    fn withLine(_: auto, val: usize): &mut ValidationErrorDetail;
    fn getLine(): usize;
    fn withColumn(_: auto, val: usize): &mut ValidationErrorDetail;
    fn getColumn(): usize;
    fn withSuggestion(_: auto, val: string): &mut ValidationErrorDetail;
    fn getSuggestion(): string;
    fn reset(_: auto);
    fn eql(other: ValidationErrorDetail): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ExecutionErrorDetail {
    code: string,
    message: string,
    path: string,
    http_status: u16,
    fn init(): ExecutionErrorDetail;
    fn withCode(_: auto, val: string): &mut ExecutionErrorDetail;
    fn getCode(): string;
    fn withMessage(_: auto, val: string): &mut ExecutionErrorDetail;
    fn getMessage(): string;
    fn withPath(_: auto, val: string): &mut ExecutionErrorDetail;
    fn getPath(): string;
    fn withHttpStatus(_: auto, val: u16): &mut ExecutionErrorDetail;
    fn getHttpStatus(): u16;
    fn reset(_: auto);
    fn eql(other: ExecutionErrorDetail): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AuthGuardErrorDetail {
    guard_name: string,
    code: string,
    message: string,
    field_name: string,
    fn init(): AuthGuardErrorDetail;
    fn withGuardName(_: auto, val: string): &mut AuthGuardErrorDetail;
    fn getGuardName(): string;
    fn withCode(_: auto, val: string): &mut AuthGuardErrorDetail;
    fn getCode(): string;
    fn withMessage(_: auto, val: string): &mut AuthGuardErrorDetail;
    fn getMessage(): string;
    fn withFieldName(_: auto, val: string): &mut AuthGuardErrorDetail;
    fn getFieldName(): string;
    fn reset(_: auto);
    fn eql(other: AuthGuardErrorDetail): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class RateLimitErrorDetail {
    code: string,
    retry_after_secs: u64,
    limit: u64,
    field_name: string,
    fn init(): RateLimitErrorDetail;
    fn withCode(_: auto, val: string): &mut RateLimitErrorDetail;
    fn getCode(): string;
    fn withRetryAfterSecs(_: auto, val: u64): &mut RateLimitErrorDetail;
    fn getRetryAfterSecs(): u64;
    fn withLimit(_: auto, val: u64): &mut RateLimitErrorDetail;
    fn getLimit(): u64;
    fn withFieldName(_: auto, val: string): &mut RateLimitErrorDetail;
    fn getFieldName(): string;
    fn reset(_: auto);
    fn eql(other: RateLimitErrorDetail): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IntCoercionResult {
    valid: bool,
    value: i32,
    overflow: bool,
    fn init(): IntCoercionResult;
    fn withValid(_: auto, val: bool): &mut IntCoercionResult;
    fn getValid(): bool;
    fn withValue(_: auto, val: i32): &mut IntCoercionResult;
    fn getValue(): i32;
    fn withOverflow(_: auto, val: bool): &mut IntCoercionResult;
    fn getOverflow(): bool;
    fn reset(_: auto);
    fn eql(other: IntCoercionResult): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FloatCoercionResult {
    valid: bool,
    is_nan: bool,
    is_inf: bool,
    from_int: bool,
    fn init(): FloatCoercionResult;
    fn withValid(_: auto, val: bool): &mut FloatCoercionResult;
    fn getValid(): bool;
    fn withIsNan(_: auto, val: bool): &mut FloatCoercionResult;
    fn getIsNan(): bool;
    fn withIsInf(_: auto, val: bool): &mut FloatCoercionResult;
    fn getIsInf(): bool;
    fn withFromInt(_: auto, val: bool): &mut FloatCoercionResult;
    fn getFromInt(): bool;
    fn reset(_: auto);
    fn eql(other: FloatCoercionResult): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class InputObjectCoercion {
    type_name: string,
    fields_provided: usize,
    defaults_applied: usize,
    missing_required: usize,
    valid: bool,
    fn init(): InputObjectCoercion;
    fn withTypeName(_: auto, val: string): &mut InputObjectCoercion;
    fn getTypeName(): string;
    fn withFieldsProvided(_: auto, val: usize): &mut InputObjectCoercion;
    fn getFieldsProvided(): usize;
    fn withDefaultsApplied(_: auto, val: usize): &mut InputObjectCoercion;
    fn getDefaultsApplied(): usize;
    fn withMissingRequired(_: auto, val: usize): &mut InputObjectCoercion;
    fn getMissingRequired(): usize;
    fn withValid(_: auto, val: bool): &mut InputObjectCoercion;
    fn getValid(): bool;
    fn reset(_: auto);
    fn eql(other: InputObjectCoercion): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class OneOfCoercionResult {
    type_name: string,
    non_null_fields: usize,
    selected_field: string,
    valid: bool,
    fn init(): OneOfCoercionResult;
    fn withTypeName(_: auto, val: string): &mut OneOfCoercionResult;
    fn getTypeName(): string;
    fn withNonNullFields(_: auto, val: usize): &mut OneOfCoercionResult;
    fn getNonNullFields(): usize;
    fn withSelectedField(_: auto, val: string): &mut OneOfCoercionResult;
    fn getSelectedField(): string;
    fn withValid(_: auto, val: bool): &mut OneOfCoercionResult;
    fn getValid(): bool;
    fn reset(_: auto);
    fn eql(other: OneOfCoercionResult): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ParsedDocCacheConfig {
    capacity: usize,
    ttl_secs: u64,
    enabled: bool,
    fn init(): ParsedDocCacheConfig;
    fn withCapacity(_: auto, val: usize): &mut ParsedDocCacheConfig;
    fn getCapacity(): usize;
    fn withTtlSecs(_: auto, val: u64): &mut ParsedDocCacheConfig;
    fn getTtlSecs(): u64;
    fn withEnabled(_: auto, val: bool): &mut ParsedDocCacheConfig;
    fn getEnabled(): bool;
    fn reset(_: auto);
    fn eql(other: ParsedDocCacheConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ParsedDocCacheStats {
    size: usize,
    hits: u64,
    misses: u64,
    evictions: u64,
    fn init(): ParsedDocCacheStats;
    fn withSize(_: auto, val: usize): &mut ParsedDocCacheStats;
    fn getSize(): usize;
    fn withHits(_: auto, val: u64): &mut ParsedDocCacheStats;
    fn getHits(): u64;
    fn withMisses(_: auto, val: u64): &mut ParsedDocCacheStats;
    fn getMisses(): u64;
    fn withEvictions(_: auto, val: u64): &mut ParsedDocCacheStats;
    fn getEvictions(): u64;
    fn reset(_: auto);
    fn eql(other: ParsedDocCacheStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ResponseCacheConfig {
    max_entries: usize,
    default_ttl_secs: u64,
    vary_by_auth: bool,
    enabled: bool,
    fn init(): ResponseCacheConfig;
    fn withMaxEntries(_: auto, val: usize): &mut ResponseCacheConfig;
    fn getMaxEntries(): usize;
    fn withDefaultTtlSecs(_: auto, val: u64): &mut ResponseCacheConfig;
    fn getDefaultTtlSecs(): u64;
    fn withVaryByAuth(_: auto, val: bool): &mut ResponseCacheConfig;
    fn getVaryByAuth(): bool;
    fn withEnabled(_: auto, val: bool): &mut ResponseCacheConfig;
    fn getEnabled(): bool;
    fn reset(_: auto);
    fn eql(other: ResponseCacheConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ResponseCacheStats {
    entries: usize,
    hits: u64,
    misses: u64,
    stale_hits: u64,
    bytes_stored: u64,
    fn init(): ResponseCacheStats;
    fn withEntries(_: auto, val: usize): &mut ResponseCacheStats;
    fn getEntries(): usize;
    fn withHits(_: auto, val: u64): &mut ResponseCacheStats;
    fn getHits(): u64;
    fn withMisses(_: auto, val: u64): &mut ResponseCacheStats;
    fn getMisses(): u64;
    fn withStaleHits(_: auto, val: u64): &mut ResponseCacheStats;
    fn getStaleHits(): u64;
    fn withBytesStored(_: auto, val: u64): &mut ResponseCacheStats;
    fn getBytesStored(): u64;
    fn reset(_: auto);
    fn eql(other: ResponseCacheStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SkipDirectiveArgs {
    if_cond: bool,
    from_variable: bool,
    var_name: string,
    fn init(): SkipDirectiveArgs;
    fn withIfCond(_: auto, val: bool): &mut SkipDirectiveArgs;
    fn getIfCond(): bool;
    fn withFromVariable(_: auto, val: bool): &mut SkipDirectiveArgs;
    fn getFromVariable(): bool;
    fn withVarName(_: auto, val: string): &mut SkipDirectiveArgs;
    fn getVarName(): string;
    fn reset(_: auto);
    fn eql(other: SkipDirectiveArgs): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IncludeDirectiveArgs {
    if_cond: bool,
    from_variable: bool,
    var_name: string,
    fn init(): IncludeDirectiveArgs;
    fn withIfCond(_: auto, val: bool): &mut IncludeDirectiveArgs;
    fn getIfCond(): bool;
    fn withFromVariable(_: auto, val: bool): &mut IncludeDirectiveArgs;
    fn getFromVariable(): bool;
    fn withVarName(_: auto, val: string): &mut IncludeDirectiveArgs;
    fn getVarName(): string;
    fn reset(_: auto);
    fn eql(other: IncludeDirectiveArgs): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DeprecatedDirectiveArgs {
    reason: string,
    has_custom_reason: bool,
    fn init(): DeprecatedDirectiveArgs;
    fn withReason(_: auto, val: string): &mut DeprecatedDirectiveArgs;
    fn getReason(): string;
    fn withHasCustomReason(_: auto, val: bool): &mut DeprecatedDirectiveArgs;
    fn getHasCustomReason(): bool;
    fn reset(_: auto);
    fn eql(other: DeprecatedDirectiveArgs): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DeferDirectiveArgs {
    if_cond: bool,
    label: string,
    has_label: bool,
    fn init(): DeferDirectiveArgs;
    fn withIfCond(_: auto, val: bool): &mut DeferDirectiveArgs;
    fn getIfCond(): bool;
    fn withLabel(_: auto, val: string): &mut DeferDirectiveArgs;
    fn getLabel(): string;
    fn withHasLabel(_: auto, val: bool): &mut DeferDirectiveArgs;
    fn getHasLabel(): bool;
    fn reset(_: auto);
    fn eql(other: DeferDirectiveArgs): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamDirectiveArgs {
    if_cond: bool,
    label: string,
    initial_count: usize,
    fn init(): StreamDirectiveArgs;
    fn withIfCond(_: auto, val: bool): &mut StreamDirectiveArgs;
    fn getIfCond(): bool;
    fn withLabel(_: auto, val: string): &mut StreamDirectiveArgs;
    fn getLabel(): string;
    fn withInitialCount(_: auto, val: usize): &mut StreamDirectiveArgs;
    fn getInitialCount(): usize;
    fn reset(_: auto);
    fn eql(other: StreamDirectiveArgs): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynFieldContextMeta {
    parent_type: string,
    field_name: string,
    arg_count: usize,
    has_parent_val: bool,
    depth: usize,
    fn init(): DynFieldContextMeta;
    fn withParentType(_: auto, val: string): &mut DynFieldContextMeta;
    fn getParentType(): string;
    fn withFieldName(_: auto, val: string): &mut DynFieldContextMeta;
    fn getFieldName(): string;
    fn withArgCount(_: auto, val: usize): &mut DynFieldContextMeta;
    fn getArgCount(): usize;
    fn withHasParentVal(_: auto, val: bool): &mut DynFieldContextMeta;
    fn getHasParentVal(): bool;
    fn withDepth(_: auto, val: usize): &mut DynFieldContextMeta;
    fn getDepth(): usize;
    fn reset(_: auto);
    fn eql(other: DynFieldContextMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynArgAccessorMeta {
    arg_name: string,
    type_name: string,
    present: bool,
    is_null: bool,
    used_default: bool,
    fn init(): DynArgAccessorMeta;
    fn withArgName(_: auto, val: string): &mut DynArgAccessorMeta;
    fn getArgName(): string;
    fn withTypeName(_: auto, val: string): &mut DynArgAccessorMeta;
    fn getTypeName(): string;
    fn withPresent(_: auto, val: bool): &mut DynArgAccessorMeta;
    fn getPresent(): bool;
    fn withIsNull(_: auto, val: bool): &mut DynArgAccessorMeta;
    fn getIsNull(): bool;
    fn withUsedDefault(_: auto, val: bool): &mut DynArgAccessorMeta;
    fn getUsedDefault(): bool;
    fn reset(_: auto);
    fn eql(other: DynArgAccessorMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DynSchemaBuildStats {
    objects: usize,
    interfaces: usize,
    unions: usize,
    enums: usize,
    scalars: usize,
    inputs: usize,
    fn init(): DynSchemaBuildStats;
    fn withObjects(_: auto, val: usize): &mut DynSchemaBuildStats;
    fn getObjects(): usize;
    fn withInterfaces(_: auto, val: usize): &mut DynSchemaBuildStats;
    fn getInterfaces(): usize;
    fn withUnions(_: auto, val: usize): &mut DynSchemaBuildStats;
    fn getUnions(): usize;
    fn withEnums(_: auto, val: usize): &mut DynSchemaBuildStats;
    fn getEnums(): usize;
    fn withScalars(_: auto, val: usize): &mut DynSchemaBuildStats;
    fn getScalars(): usize;
    fn withInputs(_: auto, val: usize): &mut DynSchemaBuildStats;
    fn getInputs(): usize;
    fn reset(_: auto);
    fn eql(other: DynSchemaBuildStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class GraphiQLPluginMeta {
    name: string,
    cdn_url: string,
    enabled: bool,
    fn init(): GraphiQLPluginMeta;
    fn withName(_: auto, val: string): &mut GraphiQLPluginMeta;
    fn getName(): string;
    fn withCdnUrl(_: auto, val: string): &mut GraphiQLPluginMeta;
    fn getCdnUrl(): string;
    fn withEnabled(_: auto, val: bool): &mut GraphiQLPluginMeta;
    fn getEnabled(): bool;
    fn reset(_: auto);
    fn eql(other: GraphiQLPluginMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SandboxEmbedConfig {
    endpoint: string,
    include_cookies: bool,
    hide_cookie_toggle: bool,
    poll_interval_ms: u64,
    fn init(): SandboxEmbedConfig;
    fn withEndpoint(_: auto, val: string): &mut SandboxEmbedConfig;
    fn getEndpoint(): string;
    fn withIncludeCookies(_: auto, val: bool): &mut SandboxEmbedConfig;
    fn getIncludeCookies(): bool;
    fn withHideCookieToggle(_: auto, val: bool): &mut SandboxEmbedConfig;
    fn getHideCookieToggle(): bool;
    fn withPollIntervalMs(_: auto, val: u64): &mut SandboxEmbedConfig;
    fn getPollIntervalMs(): u64;
    fn reset(_: auto);
    fn eql(other: SandboxEmbedConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn buildGraphiQLHtml(alloc: std.mem.Allocator, endpoint: string, title: string): ![]u8;
export class QueryCostConfig {
    max_depth: usize,
    max_complexity: usize,
    max_aliases: usize,
    max_directives: usize,
    max_tokens: usize,
    fn init(): QueryCostConfig;
    fn withMaxDepth(_: auto, val: usize): &mut QueryCostConfig;
    fn getMaxDepth(): usize;
    fn withMaxComplexity(_: auto, val: usize): &mut QueryCostConfig;
    fn getMaxComplexity(): usize;
    fn withMaxAliases(_: auto, val: usize): &mut QueryCostConfig;
    fn getMaxAliases(): usize;
    fn withMaxDirectives(_: auto, val: usize): &mut QueryCostConfig;
    fn getMaxDirectives(): usize;
    fn withMaxTokens(_: auto, val: usize): &mut QueryCostConfig;
    fn getMaxTokens(): usize;
    fn reset(_: auto);
    fn eql(other: QueryCostConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class QueryCostBreakdown {
    depth: usize,
    complexity: usize,
    alias_count: usize,
    directive_count: usize,
    fragment_spreads: usize,
    allowed: bool,
    fn init(): QueryCostBreakdown;
    fn withDepth(_: auto, val: usize): &mut QueryCostBreakdown;
    fn getDepth(): usize;
    fn withComplexity(_: auto, val: usize): &mut QueryCostBreakdown;
    fn getComplexity(): usize;
    fn withAliasCount(_: auto, val: usize): &mut QueryCostBreakdown;
    fn getAliasCount(): usize;
    fn withDirectiveCount(_: auto, val: usize): &mut QueryCostBreakdown;
    fn getDirectiveCount(): usize;
    fn withFragmentSpreads(_: auto, val: usize): &mut QueryCostBreakdown;
    fn getFragmentSpreads(): usize;
    fn withAllowed(_: auto, val: bool): &mut QueryCostBreakdown;
    fn getAllowed(): bool;
    fn reset(_: auto);
    fn eql(other: QueryCostBreakdown): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FieldWeightSpec {
    type_name: string,
    field_name: string,
    fixed_cost: usize,
    multiplier_arg: string,
    default_mult: usize,
    fn init(): FieldWeightSpec;
    fn withTypeName(_: auto, val: string): &mut FieldWeightSpec;
    fn getTypeName(): string;
    fn withFieldName(_: auto, val: string): &mut FieldWeightSpec;
    fn getFieldName(): string;
    fn withFixedCost(_: auto, val: usize): &mut FieldWeightSpec;
    fn getFixedCost(): usize;
    fn withMultiplierArg(_: auto, val: string): &mut FieldWeightSpec;
    fn getMultiplierArg(): string;
    fn withDefaultMult(_: auto, val: usize): &mut FieldWeightSpec;
    fn getDefaultMult(): usize;
    fn reset(_: auto);
    fn eql(other: FieldWeightSpec): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class QuerySecurityPolicy {
    allow_introspection: bool,
    allow_mutations: bool,
    allow_subscriptions: bool,
    require_persisted: bool,
    fn init(): QuerySecurityPolicy;
    fn withAllowIntrospection(_: auto, val: bool): &mut QuerySecurityPolicy;
    fn getAllowIntrospection(): bool;
    fn withAllowMutations(_: auto, val: bool): &mut QuerySecurityPolicy;
    fn getAllowMutations(): bool;
    fn withAllowSubscriptions(_: auto, val: bool): &mut QuerySecurityPolicy;
    fn getAllowSubscriptions(): bool;
    fn withRequirePersisted(_: auto, val: bool): &mut QuerySecurityPolicy;
    fn getRequirePersisted(): bool;
    fn reset(_: auto);
    fn eql(other: QuerySecurityPolicy): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class MultipartMixedConfig {
    boundary: string,
    chunk_flush: bool,
    max_chunks: usize,
    fn init(): MultipartMixedConfig;
    fn withBoundary(_: auto, val: string): &mut MultipartMixedConfig;
    fn getBoundary(): string;
    fn withChunkFlush(_: auto, val: bool): &mut MultipartMixedConfig;
    fn getChunkFlush(): bool;
    fn withMaxChunks(_: auto, val: usize): &mut MultipartMixedConfig;
    fn getMaxChunks(): usize;
    fn reset(_: auto);
    fn eql(other: MultipartMixedConfig): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SseEventEnvelope {
    event_name: string,
    data_len: usize,
    retry_ms: u64,
    is_complete: bool,
    fn init(): SseEventEnvelope;
    fn withEventName(_: auto, val: string): &mut SseEventEnvelope;
    fn getEventName(): string;
    fn withDataLen(_: auto, val: usize): &mut SseEventEnvelope;
    fn getDataLen(): usize;
    fn withRetryMs(_: auto, val: u64): &mut SseEventEnvelope;
    fn getRetryMs(): u64;
    fn withIsComplete(_: auto, val: bool): &mut SseEventEnvelope;
    fn getIsComplete(): bool;
    fn reset(_: auto);
    fn eql(other: SseEventEnvelope): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class BatchResponseMeta {
    total_items: usize,
    ok_items: usize,
    err_items: usize,
    total_bytes: usize,
    fn init(): BatchResponseMeta;
    fn withTotalItems(_: auto, val: usize): &mut BatchResponseMeta;
    fn getTotalItems(): usize;
    fn withOkItems(_: auto, val: usize): &mut BatchResponseMeta;
    fn getOkItems(): usize;
    fn withErrItems(_: auto, val: usize): &mut BatchResponseMeta;
    fn getErrItems(): usize;
    fn withTotalBytes(_: auto, val: usize): &mut BatchResponseMeta;
    fn getTotalBytes(): usize;
    fn reset(_: auto);
    fn eql(other: BatchResponseMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

