// Type definitions for CP

export class Pos {
    line: usize,
    column: usize,
    fn init(line: usize, column: usize): Pos;
    fn zero(): Pos;
    fn eql(other: Pos): bool;
    fn order(other: Pos): std.math.Order;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export enum ParseErrorKind {
    Syntax,
    UnexpectedToken,
    UnexpectedEof,
    InvalidNumber,
    InvalidString,
    InvalidDirectiveLocation,
    MultipleOperationsWithoutName,
    DuplicateOperationName,
    DuplicateFragmentName,
    RecursionLimit
}

export class ParseError {
    kind: ParseErrorKind,
    pos: Pos,
    message: []u8,
    fn init(alloc: std.mem.Allocator, kind: ParseErrorKind, pos: Pos, msg: &[]u8): !ParseError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export enum TokenKind {
    Eof,
    Bang,
    Dollar,
    Amp,
    LParen,
    RParen,
    Spread,
    Colon,
    Equals,
    At,
    LBracket,
    RBracket,
    LBrace,
    Pipe,
    RBrace,
    Name,
    Int,
    Float,
    String,
    BlockString
}

export class Token {
    kind: TokenKind,
    lexeme: &[]u8,
    pos: Pos,
}

export fn blockStringValue(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn unescapeString(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export class Lexer {
    src: &[]u8,
    offset: usize,
    line: usize,
    column: usize,
    fn init(src: &[]u8): Lexer;
    fn currentPos(): Pos;
    fn advance(_: auto): u8;
    fn skipIgnored(_: auto);
    fn nextToken(_: auto): !Token;
}

export enum OperationType {
    Query,
    Mutation,
    Subscription
}

export enum BaseTypeKind {
    Named,
    List
}

export class GqlType {
    kind: BaseTypeKind,
    named: Name,
    elem: (&mut GqlType)?,
    nullable: bool,
    fn namedType(alloc: std.mem.Allocator, name_str: &[]u8, nullable: bool): !GqlType;
    fn listType(alloc: std.mem.Allocator, inner: GqlType, nullable: bool): !GqlType;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class ConstArgument {
    pos: Pos,
    name: Name,
    value: ConstValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Argument {
    pos: Pos,
    name: Name,
    value: Value,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ConstDirective {
    pos: Pos,
    name: Name,
    arguments: std.ArrayListUnmanaged(ConstArgument),
    fn init(alloc: std.mem.Allocator, pos: Pos, name_str: &[]u8): !ConstDirective;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getArgument(arg_name: &[]u8): (&ConstValue)?;
}

export class Directive {
    pos: Pos,
    name: Name,
    arguments: std.ArrayListUnmanaged(Argument),
    fn init(alloc: std.mem.Allocator, pos: Pos, name_str: &[]u8): !Directive;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getArgument(arg_name: &[]u8): (&Value)?;
}

export class VariableDefinition {
    pos: Pos,
    name: Name,
    var_type: GqlType,
    directives: std.ArrayListUnmanaged(ConstDirective),
    default_value: ConstValue?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SelectionSet {
    pos: Pos,
    items: std.ArrayListUnmanaged(Selection),
    fn init(pos: Pos): SelectionSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SelectionKind {
    Field,
    FragmentSpread,
    InlineFragment
}

export class Field {
    pos: Pos,
    alias: Name?,
    name: Name,
    arguments: std.ArrayListUnmanaged(Argument),
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn responseKey(): &[]u8;
}

export class FragmentSpread {
    pos: Pos,
    fragment_name: Name,
    directives: std.ArrayListUnmanaged(Directive),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InlineFragment {
    pos: Pos,
    type_condition: Name?,
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Selection {
    kind: SelectionKind,
    field: (&mut Field)?,
    fragment_spread: (&mut FragmentSpread)?,
    inline_fragment: (&mut InlineFragment)?,
    fn fromField(alloc: std.mem.Allocator, f: Field): !Selection;
    fn fromFragmentSpread(alloc: std.mem.Allocator, fs: FragmentSpread): !Selection;
    fn fromInlineFragment(alloc: std.mem.Allocator, inf: InlineFragment): !Selection;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OperationDefinition {
    pos: Pos,
    ty: OperationType,
    name: Name?,
    variable_definitions: std.ArrayListUnmanaged(VariableDefinition),
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FragmentDefinition {
    pos: Pos,
    name: Name,
    type_condition: Name,
    directives: std.ArrayListUnmanaged(Directive),
    selection_set: SelectionSet,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExecutableDocument {
    operations: std.ArrayListUnmanaged(OperationDefinition),
    fragments: std.ArrayListUnmanaged(FragmentDefinition),
    fn init(): ExecutableDocument;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findOperation(name_str: (&[]u8)?): (&OperationDefinition)?;
    fn findFragment(name_str: &[]u8): (&FragmentDefinition)?;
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

export class InputValueDefinition {
    pos: Pos,
    description: ([]u8)?,
    name: Name,
    ty: GqlType,
    default_value: ConstValue?,
    directives: std.ArrayListUnmanaged(ConstDirective),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FieldDefinition {
    pos: Pos,
    description: ([]u8)?,
    name: Name,
    arguments: std.ArrayListUnmanaged(InputValueDefinition),
    ty: GqlType,
    directives: std.ArrayListUnmanaged(ConstDirective),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnumValueDefinition {
    pos: Pos,
    description: ([]u8)?,
    value: Name,
    directives: std.ArrayListUnmanaged(ConstDirective),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TypeKindTag {
    Scalar,
    Object,
    Interface,
    Union,
    Enum,
    InputObject
}

export class TypeDefinition {
    pos: Pos,
    extend: bool,
    description: ([]u8)?,
    name: Name,
    directives: std.ArrayListUnmanaged(ConstDirective),
    kind: TypeKindTag,
    implements: std.ArrayListUnmanaged(Name),
    fields: std.ArrayListUnmanaged(FieldDefinition),
    members: std.ArrayListUnmanaged(Name),
    enum_values: std.ArrayListUnmanaged(EnumValueDefinition),
    input_fields: std.ArrayListUnmanaged(InputValueDefinition),
    fn init(alloc: std.mem.Allocator, pos: Pos, extend: bool, name_str: &[]u8, kind: TypeKindTag): !TypeDefinition;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SchemaDefinition {
    pos: Pos,
    extend: bool,
    description: ([]u8)?,
    directives: std.ArrayListUnmanaged(ConstDirective),
    query: Name?,
    mutation: Name?,
    subscription: Name?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DirectiveDefinition {
    pos: Pos,
    description: ([]u8)?,
    name: Name,
    arguments: std.ArrayListUnmanaged(InputValueDefinition),
    is_repeatable: bool,
    locations: std.ArrayListUnmanaged(DirectiveLocation),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TypeSystemDefinitionKind {
    Schema,
    Type,
    Directive
}

export class TypeSystemDefinition {
    kind: TypeSystemDefinitionKind,
    schema: (&mut SchemaDefinition)?,
    type_def: (&mut TypeDefinition)?,
    directive: (&mut DirectiveDefinition)?,
    fn fromSchema(alloc: std.mem.Allocator, s: SchemaDefinition): !TypeSystemDefinition;
    fn fromType(alloc: std.mem.Allocator, t: TypeDefinition): !TypeSystemDefinition;
    fn fromDirective(alloc: std.mem.Allocator, d: DirectiveDefinition): !TypeSystemDefinition;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ServiceDocument {
    definitions: std.ArrayListUnmanaged(TypeSystemDefinition),
    fn init(): ServiceDocument;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findType(name_str: &[]u8): (&TypeDefinition)?;
}

export class Parser {
    alloc: std.mem.Allocator,
    lexer: Lexer,
    cur: Token,
    has_cur: bool,
    depth: usize,
    fn init(alloc: std.mem.Allocator, src: &[]u8): !Parser;
    fn peek(_: auto): !Token;
    fn peekKind(_: auto): !TokenKind;
    fn next(_: auto): !Token;
    fn expect(_: auto, kind: TokenKind): !Token;
    fn expectName(_: auto): !Token;
    fn expectKeyword(_: auto, kw: &[]u8): !Token;
    fn peekIsKeyword(_: auto, kw: &[]u8): !bool;
    fn parseStringToken(_: auto): ![]u8;
    fn parseOptDescription(_: auto): !([]u8)?;
    fn parseType(_: auto): !GqlType;
    fn parseConstValue(_: auto): !ConstValue;
    fn parseValue(_: auto): !Value;
    fn parseConstArguments(_: auto, out: &mut std.ArrayListUnmanaged(ConstArgument)): !void;
    fn parseArguments(_: auto, out: &mut std.ArrayListUnmanaged(Argument)): !void;
    fn parseConstDirectives(_: auto, out: &mut std.ArrayListUnmanaged(ConstDirective)): !void;
    fn parseDirectives(_: auto, out: &mut std.ArrayListUnmanaged(Directive)): !void;
}

export fn parseQuery(alloc: std.mem.Allocator, input: &[]u8): !ExecutableDocument;
export fn parseSchema(alloc: std.mem.Allocator, input: &[]u8): !ServiceDocument;
