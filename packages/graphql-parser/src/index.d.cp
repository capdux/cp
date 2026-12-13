// Type definitions for CP

export class Pos {
    line: usize,
    column: usize,
    fn init(line: usize, column: usize): Pos;
    fn start(): Pos;
    fn eql(other: Pos): bool;
    fn cmp(other: Pos): std.math.Order;
    fn formatTo(allocator: std.mem.Allocator): ![]u8;
}

export class Span {
    start_pos: Pos,
    end_pos: Pos,
    fn init(start_pos: Pos, end_pos: Pos): Span;
    fn eql(other: Span): bool;
}

export enum Kind {
    Punctuator,
    Name,
    IntValue,
    FloatValue,
    StringValue,
    BlockString
}

export class Token {
    kind: Kind,
    value: &[]u8,
    pos: Pos,
    fn init(kind: Kind, value: &[]u8, pos: Pos): Token;
    fn isPunct(s: &[]u8): bool;
    fn isName(s: &[]u8): bool;
    fn eql(other: Token): bool;
}

export class Checkpoint {
    position: Pos,
    off: usize,
}

export enum TokenError {
    UnexpectedEof,
    UnexpectedToken,
    UnterminatedString,
    InvalidNumber,
    InvalidEscape,
    RecursionLimitExceeded
}

export class TokenStream {
    buf: &[]u8,
    position: Pos,
    off: usize,
    recursion_limit: usize,
    depth: usize,
    last_error_pos: Pos,
    last_error_msg: &[]u8,
    fn init(src: &[]u8): TokenStream;
    fn initWithRecursionLimit(src: &[]u8, recursion_limit: usize): TokenStream;
    fn offset(): usize;
    fn currentPos(): Pos;
    fn isEof(): bool;
    fn checkpoint(): Checkpoint;
    fn reset(_: auto, cp: Checkpoint);
    fn enterRecursion(_: auto): void ! TokenError;
    fn leaveRecursion(_: auto);
    fn fail(_: auto, msg: &[]u8, err: TokenError): TokenError;
    fn peek(_: auto): Token? ! TokenError;
    fn nextOpt(_: auto): Token? ! TokenError;
    fn nextToken(_: auto): Token ! TokenError;
    fn eatPunct(_: auto, s: &[]u8): bool;
    fn eatName(_: auto, s: &[]u8): bool;
    fn expectPunct(_: auto, s: &[]u8): Token ! TokenError;
    fn expectKeyword(_: auto, s: &[]u8): Token ! TokenError;
    fn expectName(_: auto): Token ! TokenError;
    fn takeToken(_: auto): Kind ! TokenError;
    fn scanNumber(_: auto): Kind ! TokenError;
    fn scanString(_: auto): Kind ! TokenError;
    fn scanBlockString(_: auto): Kind ! TokenError;
    fn skipWhitespace(_: auto);
}

export fn isNameStart(c: u8): bool;
export fn isNameContinue(c: u8): bool;
export fn isHexDigit(c: u8): bool;
export fn checkInt(value: &[]u8): bool;
export fn checkFloat(value: &[]u8, exponent: usize?, real: usize?): bool;
export enum ParseError {
    UnexpectedEof,
    UnexpectedToken,
    UnterminatedString,
    InvalidNumber,
    InvalidEscape,
    RecursionLimitExceeded,
    InvalidDirectiveLocation,
    OutOfMemory
}

export class Number {
    val: i64,
    fn fromI64(v: i64): Number;
    fn asI64(): i64?;
    fn eql(other: Number): bool;
}

export class Argument {
    name: &[]u8,
    value: Value,
}

export class ObjectField {
    name: &[]u8,
    value: Value,
}

export union Value {
    Variable: &[]u8,
    Int: Number,
    Float: f64,
    String: &[]u8,
    Boolean: bool,
    Null: void,
    Enum: &[]u8,
    List: []Value,
    Object: []ObjectField,
}

export class Directive {
    position: Pos,
    name: &[]u8,
    arguments: []Argument,
}

export union Type {
    NamedType: &[]u8,
    ListType: &[]Type,
    NonNullType: &[]Type,
}

export fn unquoteString(allocator: std.mem.Allocator, raw: &[]u8): []u8 ! ParseError;
export fn unquoteBlockString(allocator: std.mem.Allocator, raw: &[]u8): []u8 ! ParseError;
export class Style {
    indent_width: usize,
    fn defaultStyle(): Style;
    fn withIndent(spaces: usize): Style;
}

export class Formatter {
    allocator: std.mem.Allocator,
    buf: std.ArrayList(u8),
    style: Style,
    indent: usize,
    fn init(allocator: std.mem.Allocator, style: Style): Formatter;
    fn deinit(_: auto);
    fn toOwnedSlice(_: auto): ![]u8;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn writeByte(_: auto, b: u8): !void;
    fn writeIndent(_: auto): !void;
    fn startLine(_: auto): !void;
    fn endLine(_: auto): !void;
    fn startBlock(_: auto): !void;
    fn endBlock(_: auto): !void;
    fn margin(_: auto): !void;
    fn writeQuotedString(_: auto, s: &[]u8): !void;
    fn writeDescription(_: auto, desc: (&[]u8)?): !void;
    fn formatType(_: auto, ty: Type): !void;
    fn formatValue(_: auto, val: Value): !void;
    fn formatArguments(_: auto, args: &[]Argument): !void;
    fn formatDirectives(_: auto, dirs: &[]Directive): !void;
}

export class QueryDocument {
    backing: std.mem.Allocator,
    arena: &mut std.heap.ArenaAllocator,
    definitions: []QueryDefinition,
    fn deinit(_: auto);
    fn definitionCount(): usize;
}

export union QueryDefinition {
    Operation: OperationDefinition,
    Fragment: FragmentDefinition,
}

export union OperationDefinition {
    SelectionSet: SelectionSet,
    Query: QueryOp,
    Mutation: MutationOp,
    Subscription: SubscriptionOp,
}

export class QueryOp {
    position: Pos,
    name: (&[]u8)?,
    variable_definitions: []VariableDefinition,
    directives: []Directive,
    selection_set: SelectionSet,
}

export class MutationOp {
    position: Pos,
    name: (&[]u8)?,
    variable_definitions: []VariableDefinition,
    directives: []Directive,
    selection_set: SelectionSet,
}

export class SubscriptionOp {
    position: Pos,
    name: (&[]u8)?,
    variable_definitions: []VariableDefinition,
    directives: []Directive,
    selection_set: SelectionSet,
}

export class FragmentDefinition {
    position: Pos,
    name: &[]u8,
    type_condition: TypeCondition,
    directives: []Directive,
    selection_set: SelectionSet,
}

export class VariableDefinition {
    position: Pos,
    name: &[]u8,
    var_type: Type,
    default_value: Value?,
}

export class SelectionSet {
    span: Span,
    items: []Selection,
}

export union Selection {
    Field: Field,
    FragmentSpread: FragmentSpread,
    InlineFragment: InlineFragment,
}

export class Field {
    position: Pos,
    alias: (&[]u8)?,
    name: &[]u8,
    arguments: []Argument,
    directives: []Directive,
    selection_set: SelectionSet,
}

export class FragmentSpread {
    position: Pos,
    fragment_name: &[]u8,
    directives: []Directive,
}

export union TypeCondition {
    On: &[]u8,
}

export class InlineFragment {
    position: Pos,
    type_condition: TypeCondition?,
    directives: []Directive,
    selection_set: SelectionSet,
}

export fn parseQuery(allocator: std.mem.Allocator, src: &[]u8): QueryDocument ! ParseError;
export fn parseQueryWithLimit(allocator: std.mem.Allocator, src: &[]u8, recursion_limit: usize): QueryDocument ! ParseError;
export fn formatQuery(allocator: std.mem.Allocator, doc: &QueryDocument): ![]u8;
export fn formatQueryWithStyle(allocator: std.mem.Allocator, doc: &QueryDocument, style: Style): ![]u8;
export fn minifyQuery(allocator: std.mem.Allocator, src: &[]u8): []u8 ! ParseError;
export class SchemaDocument {
    backing: std.mem.Allocator,
    arena: &mut std.heap.ArenaAllocator,
    definitions: []SchemaDefinitionItem,
    fn deinit(_: auto);
    fn definitionCount(): usize;
    fn findType(name: &[]u8): TypeDefinition?;
    fn findDirective(name: &[]u8): DirectiveDefinition?;
    fn schemaDefinition(): SchemaDefinition?;
}

export union SchemaDefinitionItem {
    SchemaDefinition: SchemaDefinition,
    TypeDefinition: TypeDefinition,
    TypeExtension: TypeExtension,
    DirectiveDefinition: DirectiveDefinition,
}

export class SchemaDefinition {
    position: Pos,
    directives: []Directive,
    query: (&[]u8)?,
    mutation: (&[]u8)?,
    subscription: (&[]u8)?,
    fn hasRootTypes(): bool;
}

export enum DirectiveLocation {
    Query,
    Mutation,
    Subscription,
    Field,
    FragmentDefinition,
    FragmentSpread,
    InlineFragment,
    VariableDefinition,
    Schema,
    Scalar,
    Object,
    FieldDefinition,
    ArgumentDefinition,
    Interface,
    Union,
    Enum,
    EnumValue,
    InputObject,
    InputFieldDefinition
}

export class DirectiveDefinition {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    arguments: []InputValue,
    repeatable: bool,
    locations: []DirectiveLocation,
}

export union TypeDefinition {
    Scalar: ScalarType,
    Object: ObjectType,
    Interface: InterfaceType,
    Union: UnionType,
    Enum: EnumType,
    InputObject: InputObjectType,
    fn typeName(): &[]u8;
    fn descriptionText(): (&[]u8)?;
}

export class ScalarType {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    directives: []Directive,
}

export class ObjectType {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    implements_interfaces: []&[]u8,
    directives: []Directive,
    fields: []FieldDef,
    fn findField(field_name: &[]u8): FieldDef?;
}

export class InterfaceType {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    implements_interfaces: []&[]u8,
    directives: []Directive,
    fields: []FieldDef,
    fn findField(field_name: &[]u8): FieldDef?;
}

export class UnionType {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    directives: []Directive,
    types: []&[]u8,
    fn containsType(type_name: &[]u8): bool;
}

export class EnumType {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    directives: []Directive,
    values: []EnumValue,
    fn containsValue(val_name: &[]u8): bool;
}

export class EnumValue {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    directives: []Directive,
}

export class InputObjectType {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    directives: []Directive,
    fields: []InputValue,
    fn findField(field_name: &[]u8): InputValue?;
}

export class FieldDef {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    arguments: []InputValue,
    field_type: Type,
    directives: []Directive,
}

export class InputValue {
    position: Pos,
    description: (&[]u8)?,
    name: &[]u8,
    value_type: Type,
    default_value: Value?,
    directives: []Directive,
}

export union TypeExtension {
    Schema: SchemaExtension,
    Scalar: ScalarTypeExtension,
    Object: ObjectTypeExtension,
    Interface: InterfaceTypeExtension,
    Union: UnionTypeExtension,
    Enum: EnumTypeExtension,
    InputObject: InputObjectTypeExtension,
}

export class SchemaExtension {
    position: Pos,
    directives: []Directive,
    query: (&[]u8)?,
    mutation: (&[]u8)?,
    subscription: (&[]u8)?,
}

export class ScalarTypeExtension {
    position: Pos,
    name: &[]u8,
    directives: []Directive,
}

export class ObjectTypeExtension {
    position: Pos,
    name: &[]u8,
    implements_interfaces: []&[]u8,
    directives: []Directive,
    fields: []FieldDef,
}

export class InterfaceTypeExtension {
    position: Pos,
    name: &[]u8,
    implements_interfaces: []&[]u8,
    directives: []Directive,
    fields: []FieldDef,
}

export class UnionTypeExtension {
    position: Pos,
    name: &[]u8,
    directives: []Directive,
    types: []&[]u8,
}

export class EnumTypeExtension {
    position: Pos,
    name: &[]u8,
    directives: []Directive,
    values: []EnumValue,
}

export class InputObjectTypeExtension {
    position: Pos,
    name: &[]u8,
    directives: []Directive,
    fields: []InputValue,
}

export fn parseSchema(allocator: std.mem.Allocator, src: &[]u8): SchemaDocument ! ParseError;
export fn parseSchemaWithLimit(allocator: std.mem.Allocator, src: &[]u8, recursion_limit: usize): SchemaDocument ! ParseError;
export fn formatSchema(allocator: std.mem.Allocator, doc: &SchemaDocument): ![]u8;
export fn formatSchemaWithStyle(allocator: std.mem.Allocator, doc: &SchemaDocument, style: Style): ![]u8;
export fn typeEql(a: Type, b: Type): bool;
export fn valueEql(a: Value, b: Value): bool;
export fn innermostTypeName(ty: Type): &[]u8;
export fn isNonNullType(ty: Type): bool;
export fn isListType(ty: Type): bool;
export fn findArgument(args: &[]Argument, name: &[]u8): Value?;
export fn findDirective(dirs: &[]Directive, name: &[]u8): Directive?;
export fn isDeprecated(dirs: &[]Directive): bool;
export fn deprecationReason(dirs: &[]Directive): (&[]u8)?;
export fn countSelections(ss: SelectionSet): usize;
export class QueryStats {
    queries: usize,
    mutations: usize,
    subscriptions: usize,
    shorthand_ops: usize,
    fragments: usize,
    total_selections: usize,
}

export fn analyzeQuery(doc: &QueryDocument): QueryStats;
export class SchemaStats {
    scalars: usize,
    objects: usize,
    interfaces: usize,
    unions: usize,
    enums: usize,
    input_objects: usize,
    directives: usize,
    extensions: usize,
}

export fn analyzeSchema(doc: &SchemaDocument): SchemaStats;
export fn findFieldArg(fld: FieldDef, name: &[]u8): InputValue?;
