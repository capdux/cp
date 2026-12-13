// Type definitions for CP

export enum ExpandErrorKind {
    Invalid,
    TypeMismatch,
    StackUnderflow
}

export fn errorMessage(err: TerminfoError): &[]u8;
export union Parameter {
    Number: i32,
    String: &[]u8,
    fn default(): Parameter;
    fn fromInt(val: i32): Parameter;
    fn fromBool(val: bool): Parameter;
    fn fromStr(val: &[]u8): Parameter;
}

export class Context {
    fixed: [26]Parameter,
    dynamic: [26]Parameter,
    fn init(): Context;
}

export fn expandInto(allocator: std.mem.Allocator, template: &[]u8, output: &mut std.ArrayList(u8), parameters: &[]Parameter, context: &mut Context): void ! TerminfoError;
export fn expandToOwned(allocator: std.mem.Allocator, template: &[]u8, parameters: &[]Parameter, context_opt: (&mut Context)?): []u8 ! TerminfoError;
export union Value {
    True: void,
    Number: i32,
    String: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Value;
    fn eql(other: Value): bool;
}

export class Expansion {
    template: &[]u8,
    params: [9]Parameter,
    param_count: usize,
    context: (&mut Context)?,
    fn init(template: &[]u8): Expansion;
    fn with(ctx: &mut Context): Expansion;
    fn arg(_: auto, param: Parameter): &mut Expansion;
    fn to(allocator: std.mem.Allocator, output: &mut std.ArrayList(u8)): void ! TerminfoError;
    fn toVec(allocator: std.mem.Allocator): []u8 ! TerminfoError;
}

export fn BoolCapability(comptime cap_name: &[]u8): type;
export fn NumberCapability(comptime cap_name: &[]u8): type;
export fn StringCapability(comptime cap_name: &[]u8): type;
export class Database {
    term_name: []u8,
    term_aliases: std.ArrayList([]u8),
    term_description: []u8,
    inner: std.StringHashMap(Value),
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator): Builder;
    fn fromEnv(allocator: std.mem.Allocator): Database ! TerminfoError;
    fn fromName(allocator: std.mem.Allocator, term: &[]u8): Database ! TerminfoError;
    fn fromPath(allocator: std.mem.Allocator, path: &[]u8): Database ! TerminfoError;
    fn fromBuffer(allocator: std.mem.Allocator, buffer: &[]u8): Database ! TerminfoError;
    fn deinit(_: auto);
    fn name(): &[]u8;
    fn aliases(): &[][]u8;
    fn description(): &[]u8;
    fn get(comptime C: type): C?;
    fn raw(cap_name: &[]u8): (&Value)?;
}

export class Builder {
    term_name: ([]u8)?,
    term_aliases: std.ArrayList([]u8),
    term_description: ([]u8)?,
    inner: std.StringHashMap(Value),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Builder;
    fn deinit(_: auto);
    fn name(_: auto, value: &[]u8): &mut Builder ! TerminfoError;
    fn aliases(_: auto, list: &[]&[]u8): &mut Builder ! TerminfoError;
    fn description(_: auto, value: &[]u8): &mut Builder ! TerminfoError;
    fn set(_: auto, cap_value: auto): &mut Builder ! TerminfoError;
    fn raw(_: auto, cap_name: &[]u8, value: Value): &mut Builder ! TerminfoError;
    fn build(_: auto): Database ! TerminfoError;
}

export class NamePair {
    long: &[]u8,
    short: &[]u8,
}

export fn booleanName(index: usize): (&[]u8)?;
export fn booleanIndex(name: &[]u8): u16?;
export fn numberName(index: usize): (&[]u8)?;
export fn numberIndex(name: &[]u8): u16?;
export fn stringName(index: usize): (&[]u8)?;
export fn stringIndex(name: &[]u8): u16?;
export fn terminfoShort(long_name: &[]u8): (&[]u8)?;
export fn termcapShort(long_name: &[]u8): (&[]u8)?;
export fn resolveAlias(name: &[]u8): &[]u8;
export fn isWs(ch: u8): bool;
export fn isEol(ch: u8): bool;
export fn isPrintableNoPipe(ch: u8): bool;
export fn isPrintableNoComma(ch: u8): bool;
export fn isPrintableNoControl(ch: u8): bool;
export fn parseNumber(bytes: &[]u8): i32;
export fn unescape(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export union Constant {
    Character: u8,
    Integer: i32,
}

export union Variable {
    Length: void,
    Push: u8,
    Set: struct { dynamic: bool, index: u8 },
    Get: struct { dynamic: bool, index: u8 },
}

export enum Unary {
    Not,
    BitNot
}

export enum Binary {
    Add,
    Subtract,
    Multiply,
    Divide,
    Remainder,
    BitAnd,
    BitOr,
    BitXor,
    And,
    Or,
    Equal,
    Greater,
    Lesser
}

export union Operation {
    Increment: void,
    UnaryOp: Unary,
    BinaryOp: Binary,
}

export enum Conditional {
    If,
    Then,
    Else,
    End
}

export enum Format {
    Chr,
    Uni,
    Str,
    Decimal,
    Oct,
    Hex,
    HexUpper
}

export class Flags {
    width: usize,
    precision: usize,
    alternate: bool,
    left: bool,
    sign: bool,
    space: bool,
}

export class Print {
    flags: Flags,
    format: Format,
}

export union ExpansionItem {
    String: &[]u8,
    ConstantItem: Constant,
    VariableItem: Variable,
    OperationItem: Operation,
    ConditionalItem: Conditional,
    PrintItem: Print,
}

export class ExpansionParseResult {
    rest: &[]u8,
    item: ExpansionItem,
}

export fn parseExpansion(input: &[]u8): ExpansionParseResult?;
export class SourceDefinition {
    name: &[]u8,
    aliases: std.ArrayList([]const u8),
    description: &[]u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class SourceStringEntry {
    name: &[]u8,
    value: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export class SourceNumberEntry {
    name: &[]u8,
    value: i16,
}

export union SourceItem {
    Comment: &[]u8,
    Definition: SourceDefinition,
    True: &[]u8,
    Number: SourceNumberEntry,
    String: SourceStringEntry,
    Disable: &[]u8,
    fn deinit(_: auto);
}

export class SourceParseResult {
    rest: &[]u8,
    item: SourceItem,
}

export fn parseSource(allocator: std.mem.Allocator, input: &[]u8): !SourceParseResult?;
export class CompiledStandard {
    booleans: []bool,
    numbers: []i32,
    strings: []i32,
    table: &[]u8,
}

export class CompiledExtended {
    booleans: []bool,
    numbers: []i32,
    strings: []i32,
    names: []i32,
    table: &[]u8,
}

export class CompiledDatabase {
    names: &[]u8,
    standard: CompiledStandard,
    extended: CompiledExtended?,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn intoDatabase(allocator: std.mem.Allocator): Database ! TerminfoError;
}

export fn parseCompiled(allocator: std.mem.Allocator, input: &[]u8): CompiledDatabase ! TerminfoError;
