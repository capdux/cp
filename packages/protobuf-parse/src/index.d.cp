// Type definitions for CP

export fn camelCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn jsonName(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn snakeCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn isIdentStart(c: u8): bool;
export fn isIdentContinue(c: u8): bool;
export fn isValidIdent(s: &[]u8): bool;
export fn mapEntryMessageName(allocator: std.mem.Allocator, field_name: &[]u8): ![]u8;
export fn syntheticOneofName(allocator: std.mem.Allocator, field_name: &[]u8): ![]u8;
export error PathError { EmptyIdent, InvalidIdentChar, InvalidAbsPath, InvalidRelPath, InvalidProtoPath, OutOfMemory }

export class ProtobufIdent {
    raw: &[]u8,
    fn init(s: &[]u8): !ProtobufIdent;
    fn initOwned(allocator: std.mem.Allocator, s: &[]u8): !ProtobufIdent;
    fn deinit(_: ProtobufIdent, allocator: std.mem.Allocator);
    fn asStr(_: ProtobufIdent): &[]u8;
    fn eql(_: ProtobufIdent, other: ProtobufIdent): bool;
    fn eqlStr(_: ProtobufIdent, other: &[]u8): bool;
}

export class ProtobufRelPath {
    path: &[]u8,
    fn empty(allocator: std.mem.Allocator): !ProtobufRelPath;
    fn fromSlice(allocator: std.mem.Allocator, s: &[]u8): !ProtobufRelPath;
    fn fromIdent(allocator: std.mem.Allocator, ident: ProtobufIdent): !ProtobufRelPath;
    fn deinit(_: ProtobufRelPath, allocator: std.mem.Allocator);
    fn clone(_: ProtobufRelPath, allocator: std.mem.Allocator): !ProtobufRelPath;
    fn asStr(_: ProtobufRelPath): &[]u8;
    fn isEmpty(_: ProtobufRelPath): bool;
    fn eql(_: ProtobufRelPath, other: ProtobufRelPath): bool;
    fn eqlStr(_: ProtobufRelPath, s: &[]u8): bool;
    fn splitFirstComp(_: ProtobufRelPath): SplitRelResult?;
    fn splitLastComp(_: ProtobufRelPath): SplitLastResult?;
    fn pushSimple(_: ProtobufRelPath, allocator: std.mem.Allocator, ident: &[]u8): !void;
    fn pushRelative(_: ProtobufRelPath, allocator: std.mem.Allocator, other: &[]u8): !void;
    fn appendSimple(_: ProtobufRelPath, allocator: std.mem.Allocator, suffix: &[]u8): !void;
    fn componentCount(_: ProtobufRelPath): usize;
    fn toAbsolute(_: ProtobufRelPath, allocator: std.mem.Allocator): !ProtobufAbsPath;
}

export class SplitRelResult {
    first: &[]u8,
    rem: &[]u8,
}

export class SplitLastResult {
    parent: &[]u8,
    last: &[]u8,
}

export class ProtobufAbsPath {
    path: &[]u8,
    fn root(allocator: std.mem.Allocator): !ProtobufAbsPath;
    fn fromSlice(allocator: std.mem.Allocator, s: &[]u8): !ProtobufAbsPath;
    fn fromPackage(allocator: std.mem.Allocator, pkg: &[]u8): !ProtobufAbsPath;
    fn deinit(_: ProtobufAbsPath, allocator: std.mem.Allocator);
    fn clone(_: ProtobufAbsPath, allocator: std.mem.Allocator): !ProtobufAbsPath;
    fn asStr(_: ProtobufAbsPath): &[]u8;
    fn asRelativeStr(_: ProtobufAbsPath): &[]u8;
    fn isRoot(_: ProtobufAbsPath): bool;
    fn eql(_: ProtobufAbsPath, other: ProtobufAbsPath): bool;
    fn eqlStr(_: ProtobufAbsPath, s: &[]u8): bool;
    fn pushSimple(_: ProtobufAbsPath, allocator: std.mem.Allocator, ident: &[]u8): !void;
    fn pushRelative(_: ProtobufAbsPath, allocator: std.mem.Allocator, rel: &[]u8): !void;
    fn pop(_: ProtobufAbsPath, allocator: std.mem.Allocator): !bool;
    fn lastIdent(_: ProtobufAbsPath): (&[]u8)?;
    fn parentSlice(_: ProtobufAbsPath): (&[]u8)?;
    fn removePrefix(_: ProtobufAbsPath, prefix: &[]u8): (&[]u8)?;
    fn selfAndParents(_: ProtobufAbsPath, allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8);
}

export enum ProtobufPathKind {
    Abs,
    Rel
}

export class ProtobufPath {
    kind: ProtobufPathKind,
    raw: &[]u8,
    fn fromSlice(allocator: std.mem.Allocator, s: &[]u8): !ProtobufPath;
    fn deinit(_: ProtobufPath, allocator: std.mem.Allocator);
    fn clone(_: ProtobufPath, allocator: std.mem.Allocator): !ProtobufPath;
    fn asStr(_: ProtobufPath): &[]u8;
    fn isAbs(_: ProtobufPath): bool;
    fn isRel(_: ProtobufPath): bool;
    fn eql(_: ProtobufPath, other: ProtobufPath): bool;
    fn eqlStr(_: ProtobufPath, s: &[]u8): bool;
}

export class ProtoPath {
    path: &[]u8,
    fn fromSlice(allocator: std.mem.Allocator, s: &[]u8): !ProtoPath;
    fn deinit(_: ProtoPath, allocator: std.mem.Allocator);
    fn clone(_: ProtoPath, allocator: std.mem.Allocator): !ProtoPath;
    fn asStr(_: ProtoPath): &[]u8;
    fn eql(_: ProtoPath, other: ProtoPath): bool;
    fn fileName(_: ProtoPath): &[]u8;
    fn fileStem(_: ProtoPath): &[]u8;
    fn parentDir(_: ProtoPath): &[]u8;
}

export fn stripIncludePrefix(allocator: std.mem.Allocator, file_path: &[]u8, include_dir: &[]u8): !ProtoPath?;
export error LexerError { UnexpectedEof, UnterminatedString, UnterminatedBlockComment, InvalidEscapeSequence, InvalidNumberLiteral, IntegerOverflow, UnexpectedToken, UnexpectedChar, OutOfMemory }

export class Loc {
    line: u32,
    col: u32,
    fn start(): Loc;
    fn eql(_: Loc, other: Loc): bool;
}

export enum TokenKind {
    Ident,
    Symbol,
    IntLit,
    FloatLit,
    StrLit,
    Eof
}

export class StrLit {
    escaped: &[]u8,
    fn fromEscaped(allocator: std.mem.Allocator, s: &[]u8): !StrLit;
    fn deinit(_: StrLit, allocator: std.mem.Allocator);
    fn clone(_: StrLit, allocator: std.mem.Allocator): !StrLit;
    fn asEscaped(_: StrLit): &[]u8;
    fn eql(_: StrLit, other: StrLit): bool;
    fn quoted(_: StrLit, allocator: std.mem.Allocator): ![]u8;
    fn decodeBytes(_: StrLit, allocator: std.mem.Allocator): ![]u8;
    fn decodeUtf8(_: StrLit, allocator: std.mem.Allocator): ![]u8;
}

export fn formatProtobufFloat(allocator: std.mem.Allocator, v: f64): ![]u8;
export class Token {
    kind: TokenKind,
    loc: Loc,
    text: &[]u8,
    symbol: u8,
    int_val: u64,
    float_val: f64,
    fn eof(loc: Loc): Token;
    fn isEof(_: Token): bool;
    fn isIdent(_: Token, s: &[]u8): bool;
    fn isSymbol(_: Token, sym: u8): bool;
}

export class Tokenizer {
    input: &[]u8,
    pos: usize,
    line: u32,
    col: u32,
    peeked: Token?,
    fn init(input: &[]u8): Tokenizer;
    fn loc(_: Tokenizer): Loc;
    fn currentByte(_: Tokenizer): u8?;
    fn peekByteAt(_: Tokenizer, offset: usize): u8?;
    fn advanceByte(_: Tokenizer): u8?;
    fn skipWsAndComments(_: Tokenizer): !void;
    fn peek(_: Tokenizer): !Token;
    fn next(_: Tokenizer): !Token;
    fn isEof(_: Tokenizer): !bool;
    fn lookaheadIsSymbol(_: Tokenizer, sym: u8): !bool;
    fn lookaheadIsIdent(_: Tokenizer, ident: &[]u8): !bool;
    fn lookaheadIsAnyIdent(_: Tokenizer): !bool;
    fn lookaheadIsStrLit(_: Tokenizer): !bool;
    fn lookaheadIsIntLit(_: Tokenizer): !bool;
    fn nextSymbolIfEq(_: Tokenizer, sym: u8): !bool;
    fn nextSymbolExpectEq(_: Tokenizer, sym: u8): !void;
    fn nextIdentIfEq(_: Tokenizer, ident: &[]u8): !bool;
    fn nextIdentExpectEq(_: Tokenizer, ident: &[]u8): !void;
    fn nextIdent(_: Tokenizer): !&[]u8;
    fn nextIntLit(_: Tokenizer): !u64;
    fn nextStrLit(_: Tokenizer, allocator: std.mem.Allocator): !StrLit;
    fn nextStrLitDecoded(_: Tokenizer, allocator: std.mem.Allocator): ![]u8;
    fn scanNextToken(_: Tokenizer): !Token;
    fn scanNumber(_: Tokenizer, start_loc: Loc): !Token;
}

export class RangeInclusive {
    start: i32,
    end: i32,
    fn single(v: i32): RangeInclusive;
    fn init(start: i32, end: i32): RangeInclusive;
    fn contains(_: RangeInclusive, v: i32): bool;
    fn eql(_: RangeInclusive, other: RangeInclusive): bool;
}

export enum Syntax {
    Proto2,
    Proto3
}

export enum Rule {
    Optional,
    Repeated,
    Required
}

export enum ImportVis {
    Default,
    Public,
    Weak
}

export class Import {
    path: ProtoPath,
    vis: ImportVis,
    fn deinit(_: Import, allocator: std.mem.Allocator);
}

export class AnyTypeUrl {
    prefix: []u8,
    full_type_name: ProtobufPath,
    fn deinit(_: AnyTypeUrl, allocator: std.mem.Allocator);
    fn format(_: AnyTypeUrl, allocator: std.mem.Allocator): ![]u8;
}

export enum ConstantMessageFieldNameTag {
    Regular,
    Extension,
    AnyTypeUrl
}

export class ConstantMessageFieldName {
    tag: ConstantMessageFieldNameTag,
    regular: &[]u8,
    extension: ProtobufPath?,
    any_type_url: AnyTypeUrl?,
    fn initRegular(allocator: std.mem.Allocator, name: &[]u8): !ConstantMessageFieldName;
    fn initExtension(path: ProtobufPath): ConstantMessageFieldName;
    fn initAnyTypeUrl(url: AnyTypeUrl): ConstantMessageFieldName;
    fn deinit(_: ConstantMessageFieldName, allocator: std.mem.Allocator);
    fn format(_: ConstantMessageFieldName, allocator: std.mem.Allocator): ![]u8;
}

export class ConstantMessageEntry {
    name: ConstantMessageFieldName,
    value: ProtobufConstant,
    fn deinit(_: ConstantMessageEntry, allocator: std.mem.Allocator);
}

export class ProtobufConstantMessage {
    fields: std.ArrayListUnmanaged(ConstantMessageEntry),
    fn empty(): ProtobufConstantMessage;
    fn deinit(_: ProtobufConstantMessage, allocator: std.mem.Allocator);
    fn format(_: ProtobufConstantMessage, allocator: std.mem.Allocator): ![]u8;
}

export enum ProtobufConstantTag {
    U64,
    I64,
    F64,
    Bool,
    Ident,
    String,
    ProtoMessage,
    Repeated
}

export class ProtobufConstant {
    tag: ProtobufConstantTag,
    u64_val: u64,
    i64_val: i64,
    f64_val: f64,
    bool_val: bool,
    ident_val: ProtobufPath?,
    str_val: StrLit?,
    msg_val: (&mut ProtobufConstantMessage)?,
    repeated_val: std.ArrayListUnmanaged(ProtobufConstant),
    fn fromU64(v: u64): ProtobufConstant;
    fn fromI64(v: i64): ProtobufConstant;
    fn fromF64(v: f64): ProtobufConstant;
    fn fromBool(v: bool): ProtobufConstant;
    fn fromIdent(path: ProtobufPath): ProtobufConstant;
    fn fromString(lit: StrLit): ProtobufConstant;
    fn fromMessage(allocator: std.mem.Allocator, msg: ProtobufConstantMessage): !ProtobufConstant;
    fn fromRepeated(items: std.ArrayListUnmanaged(ProtobufConstant)): ProtobufConstant;
    fn deinit(_: ProtobufConstant, allocator: std.mem.Allocator);
    fn format(_: ProtobufConstant, allocator: std.mem.Allocator): ![]u8;
}

export class OptionNamePart {
    is_extension: bool,
    name: []u8,
    fn direct(allocator: std.mem.Allocator, ident: &[]u8): !OptionNamePart;
    fn ext(allocator: std.mem.Allocator, path: &[]u8): !OptionNamePart;
    fn deinit(_: OptionNamePart, allocator: std.mem.Allocator);
}

export class ProtobufOptionName {
    is_builtin: bool,
    builtin_name: &[]u8,
    ext_parts: std.ArrayListUnmanaged(OptionNamePart),
    fn simple(allocator: std.mem.Allocator, name: &[]u8): !ProtobufOptionName;
    fn ext(parts: std.ArrayListUnmanaged(OptionNamePart)): ProtobufOptionName;
    fn deinit(_: ProtobufOptionName, allocator: std.mem.Allocator);
    fn format(_: ProtobufOptionName, allocator: std.mem.Allocator): ![]u8;
}

export class ProtobufOption {
    name: ProtobufOptionName,
    value: ProtobufConstant,
    fn deinit(_: ProtobufOption, allocator: std.mem.Allocator);
}

export enum FieldTypeTag {
    Int32,
    Int64,
    Uint32,
    Uint64,
    Sint32,
    Sint64,
    Bool,
    Fixed64,
    Sfixed64,
    Double,
    String,
    Bytes,
    Fixed32,
    Sfixed32,
    Float,
    MessageOrEnum,
    Map,
    Group
}

export class MapFieldType {
    key: FieldType,
    value: FieldType,
    fn deinit(_: MapFieldType, allocator: std.mem.Allocator);
}

export class Group {
    name: []u8,
    fields: std.ArrayListUnmanaged(Field),
    fn deinit(_: Group, allocator: std.mem.Allocator);
}

export class FieldType {
    tag: FieldTypeTag,
    path: ProtobufPath?,
    map_type: (&mut MapFieldType)?,
    group: (&mut Group)?,
    fn primitive(tag: FieldTypeTag): FieldType;
    fn messageOrEnum(path: ProtobufPath): FieldType;
    fn map(allocator: std.mem.Allocator, key: FieldType, val: FieldType): !FieldType;
    fn groupType(allocator: std.mem.Allocator, g: Group): !FieldType;
    fn deinit(_: FieldType, allocator: std.mem.Allocator);
    fn isScalar(_: FieldType): bool;
    fn isValidMapKey(_: FieldType): bool;
}

export class Field {
    loc: Loc,
    name: []u8,
    rule: Rule?,
    typ: FieldType,
    number: i32,
    options: std.ArrayListUnmanaged(ProtobufOption),
    fn deinit(_: Field, allocator: std.mem.Allocator);
}

export class OneOf {
    loc: Loc,
    name: []u8,
    fields: std.ArrayListUnmanaged(Field),
    options: std.ArrayListUnmanaged(ProtobufOption),
    fn deinit(_: OneOf, allocator: std.mem.Allocator);
}

export class EnumValue {
    loc: Loc,
    name: []u8,
    number: i32,
    options: std.ArrayListUnmanaged(ProtobufOption),
    fn deinit(_: EnumValue, allocator: std.mem.Allocator);
}

export class Enumeration {
    loc: Loc,
    name: []u8,
    values: std.ArrayListUnmanaged(EnumValue),
    options: std.ArrayListUnmanaged(ProtobufOption),
    reserved_nums: std.ArrayListUnmanaged(RangeInclusive),
    reserved_names: std.ArrayListUnmanaged([]u8),
    fn deinit(_: Enumeration, allocator: std.mem.Allocator);
    fn valueByName(_: Enumeration, name: &[]u8): EnumValue?;
}

export class Extension {
    loc: Loc,
    extendee: ProtobufPath,
    field: Field,
    fn deinit(_: Extension, allocator: std.mem.Allocator);
}

export class ProtoMessage {
    loc: Loc,
    name: []u8,
    fields: std.ArrayListUnmanaged(Field),
    oneofs: std.ArrayListUnmanaged(OneOf),
    reserved_nums: std.ArrayListUnmanaged(RangeInclusive),
    reserved_names: std.ArrayListUnmanaged([]u8),
    messages: std.ArrayListUnmanaged(ProtoMessage),
    enums: std.ArrayListUnmanaged(Enumeration),
    options: std.ArrayListUnmanaged(ProtobufOption),
    extension_ranges: std.ArrayListUnmanaged(RangeInclusive),
    extensions: std.ArrayListUnmanaged(Extension),
    fn init(loc: Loc, name: []u8): ProtoMessage;
    fn deinit(_: ProtoMessage, allocator: std.mem.Allocator);
    fn fieldByName(_: ProtoMessage, name: &[]u8): Field?;
    fn totalFieldCount(_: ProtoMessage): usize;
}

export class Method {
    loc: Loc,
    name: []u8,
    input_type: ProtobufPath,
    output_type: ProtobufPath,
    client_streaming: bool,
    server_streaming: bool,
    options: std.ArrayListUnmanaged(ProtobufOption),
    fn deinit(_: Method, allocator: std.mem.Allocator);
}

export class Service {
    loc: Loc,
    name: []u8,
    methods: std.ArrayListUnmanaged(Method),
    options: std.ArrayListUnmanaged(ProtobufOption),
    fn deinit(_: Service, allocator: std.mem.Allocator);
}

export class FileDescriptor {
    imports: std.ArrayListUnmanaged(Import),
    package: ProtobufAbsPath,
    syntax: Syntax,
    edition: ([]u8)?,
    messages: std.ArrayListUnmanaged(ProtoMessage),
    enums: std.ArrayListUnmanaged(Enumeration),
    extensions: std.ArrayListUnmanaged(Extension),
    services: std.ArrayListUnmanaged(Service),
    options: std.ArrayListUnmanaged(ProtobufOption),
    fn init(allocator: std.mem.Allocator): !FileDescriptor;
    fn deinit(_: FileDescriptor, allocator: std.mem.Allocator);
    fn messageByName(_: FileDescriptor, name: &[]u8): ProtoMessage?;
    fn enumByName(_: FileDescriptor, name: &[]u8): Enumeration?;
    fn serviceByName(_: FileDescriptor, name: &[]u8): Service?;
}

export enum FieldDescriptorType {
    TypeDouble = 1,
    TypeFloat = 2,
    TypeInt64 = 3,
    TypeUint64 = 4,
    TypeInt32 = 5,
    TypeFixed64 = 6,
    TypeFixed32 = 7,
    TypeBool = 8,
    TypeString = 9,
    TypeGroup = 10,
    TypeMessage = 11,
    TypeBytes = 12,
    TypeUint32 = 13,
    TypeEnum = 14,
    TypeSfixed32 = 15,
    TypeSfixed64 = 16,
    TypeSint32 = 17,
    TypeSint64 = 18
}

export enum FieldDescriptorLabel {
    LabelOptional = 1,
    LabelRequired = 2,
    LabelRepeated = 3
}

export enum OptimizeMode {
    Speed = 1,
    CodeSize = 2,
    LiteRuntime = 3
}

export enum FieldCType {
    String = 0,
    Cord = 1,
    StringPiece = 2
}

export enum FieldJsType {
    JsNormal = 0,
    JsString = 1,
    JsNumber = 2
}

export enum IdempotencyLevel {
    IdempotencyUnknown = 0,
    NoSideEffects = 1,
    Idempotent = 2
}

export class UninterpretedOptionNamePart {
    name_part: []u8,
    is_extension: bool,
    fn deinit(_: UninterpretedOptionNamePart, allocator: std.mem.Allocator);
}

export class UninterpretedOption {
    name: std.ArrayListUnmanaged(UninterpretedOptionNamePart),
    identifier_value: ([]u8)?,
    positive_int_value: u64?,
    negative_int_value: i64?,
    double_value: f64?,
    string_value: ([]u8)?,
    aggregate_value: ([]u8)?,
    fn empty(): UninterpretedOption;
    fn deinit(_: UninterpretedOption, allocator: std.mem.Allocator);
}

export class FileOptions {
    java_package: ([]u8)?,
    java_outer_classname: ([]u8)?,
    java_multiple_files: bool?,
    java_generate_equals_and_hash: bool?,
    java_string_check_utf8: bool?,
    optimize_for: OptimizeMode?,
    go_package: ([]u8)?,
    cc_generic_services: bool?,
    java_generic_services: bool?,
    py_generic_services: bool?,
    deprecated: bool?,
    cc_enable_arenas: bool?,
    objc_class_prefix: ([]u8)?,
    csharp_namespace: ([]u8)?,
    swift_prefix: ([]u8)?,
    php_class_prefix: ([]u8)?,
    php_namespace: ([]u8)?,
    ruby_package: ([]u8)?,
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): FileOptions;
    fn deinit(_: FileOptions, allocator: std.mem.Allocator);
}

export class MessageOptions {
    message_set_wire_format: bool?,
    no_standard_descriptor_accessor: bool?,
    deprecated: bool?,
    map_entry: bool?,
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): MessageOptions;
    fn deinit(_: MessageOptions, allocator: std.mem.Allocator);
}

export class FieldOptions {
    ctype: FieldCType?,
    is_packed: bool?,
    jstype: FieldJsType?,
    lazy: bool?,
    unverified_lazy: bool?,
    deprecated: bool?,
    weak: bool?,
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): FieldOptions;
    fn deinit(_: FieldOptions, allocator: std.mem.Allocator);
}

export class OneofOptions {
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): OneofOptions;
    fn deinit(_: OneofOptions, allocator: std.mem.Allocator);
}

export class EnumOptions {
    allow_alias: bool?,
    deprecated: bool?,
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): EnumOptions;
    fn deinit(_: EnumOptions, allocator: std.mem.Allocator);
}

export class EnumValueOptions {
    deprecated: bool?,
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): EnumValueOptions;
    fn deinit(_: EnumValueOptions, allocator: std.mem.Allocator);
}

export class ServiceOptions {
    deprecated: bool?,
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): ServiceOptions;
    fn deinit(_: ServiceOptions, allocator: std.mem.Allocator);
}

export class MethodOptions {
    deprecated: bool?,
    idempotency_level: IdempotencyLevel?,
    uninterpreted_option: std.ArrayListUnmanaged(UninterpretedOption),
    fn empty(): MethodOptions;
    fn deinit(_: MethodOptions, allocator: std.mem.Allocator);
}

export class DescriptorRange {
    start: i32,
    end: i32,
}

export class FieldDescriptorProto {
    name: []u8,
    number: i32,
    label: FieldDescriptorLabel,
    typ: FieldDescriptorType,
    type_name: ([]u8)?,
    extendee: ([]u8)?,
    default_value: ([]u8)?,
    oneof_index: i32?,
    json_name: ([]u8)?,
    proto3_optional: bool,
    options: FieldOptions,
    fn init(name: []u8, number: i32, label: FieldDescriptorLabel, typ: FieldDescriptorType): FieldDescriptorProto;
    fn deinit(_: FieldDescriptorProto, allocator: std.mem.Allocator);
}

export class OneofDescriptorProto {
    name: []u8,
    options: OneofOptions,
    fn deinit(_: OneofDescriptorProto, allocator: std.mem.Allocator);
}

export class EnumValueDescriptorProto {
    name: []u8,
    number: i32,
    options: EnumValueOptions,
    fn deinit(_: EnumValueDescriptorProto, allocator: std.mem.Allocator);
}

export class EnumDescriptorProto {
    name: []u8,
    value: std.ArrayListUnmanaged(EnumValueDescriptorProto),
    options: EnumOptions,
    reserved_range: std.ArrayListUnmanaged(DescriptorRange),
    reserved_name: std.ArrayListUnmanaged([]u8),
    fn init(name: []u8): EnumDescriptorProto;
    fn deinit(_: EnumDescriptorProto, allocator: std.mem.Allocator);
}

export class DescriptorProto {
    name: []u8,
    field: std.ArrayListUnmanaged(FieldDescriptorProto),
    extension: std.ArrayListUnmanaged(FieldDescriptorProto),
    nested_type: std.ArrayListUnmanaged(DescriptorProto),
    enum_type: std.ArrayListUnmanaged(EnumDescriptorProto),
    extension_range: std.ArrayListUnmanaged(DescriptorRange),
    oneof_decl: std.ArrayListUnmanaged(OneofDescriptorProto),
    options: MessageOptions,
    reserved_range: std.ArrayListUnmanaged(DescriptorRange),
    reserved_name: std.ArrayListUnmanaged([]u8),
    fn init(name: []u8): DescriptorProto;
    fn deinit(_: DescriptorProto, allocator: std.mem.Allocator);
    fn fieldByName(_: DescriptorProto, name: &[]u8): FieldDescriptorProto?;
    fn nestedTypeByName(_: DescriptorProto, name: &[]u8): DescriptorProto?;
}

export class MethodDescriptorProto {
    name: []u8,
    input_type: []u8,
    output_type: []u8,
    options: MethodOptions,
    client_streaming: bool,
    server_streaming: bool,
    fn deinit(_: MethodDescriptorProto, allocator: std.mem.Allocator);
}

export class ServiceDescriptorProto {
    name: []u8,
    method: std.ArrayListUnmanaged(MethodDescriptorProto),
    options: ServiceOptions,
    fn init(name: []u8): ServiceDescriptorProto;
    fn deinit(_: ServiceDescriptorProto, allocator: std.mem.Allocator);
}

export class FileDescriptorProto {
    name: []u8,
    package: ([]u8)?,
    dependency: std.ArrayListUnmanaged([]u8),
    public_dependency: std.ArrayListUnmanaged(i32),
    weak_dependency: std.ArrayListUnmanaged(i32),
    message_type: std.ArrayListUnmanaged(DescriptorProto),
    enum_type: std.ArrayListUnmanaged(EnumDescriptorProto),
    service: std.ArrayListUnmanaged(ServiceDescriptorProto),
    extension: std.ArrayListUnmanaged(FieldDescriptorProto),
    options: FileOptions,
    syntax: ([]u8)?,
    fn init(name: []u8): FileDescriptorProto;
    fn deinit(_: FileDescriptorProto, allocator: std.mem.Allocator);
    fn messageByName(_: FileDescriptorProto, name: &[]u8): DescriptorProto?;
    fn enumByName(_: FileDescriptorProto, name: &[]u8): EnumDescriptorProto?;
    fn serviceByName(_: FileDescriptorProto, name: &[]u8): ServiceDescriptorProto?;
}

export class FileDescriptorSet {
    file: std.ArrayListUnmanaged(FileDescriptorProto),
    fn empty(): FileDescriptorSet;
    fn deinit(_: FileDescriptorSet, allocator: std.mem.Allocator);
    fn fileByName(_: FileDescriptorSet, name: &[]u8): FileDescriptorProto?;
}

export error ParseError { UnexpectedEof, UnexpectedToken, UnexpectedChar, UnterminatedString, UnterminatedBlockComment, InvalidEscapeSequence, InvalidNumberLiteral, IntegerOverflow, UnknownSyntax, InvalidFieldNumber, InvalidMapKeyType, GroupNameMustBeCapitalized, DuplicateSyntax, DuplicatePackage, ExpectedFieldRuleInProto2, RequiredFieldNotAllowedInProto3, GroupNotAllowedInProto3, InvalidRange, EmptyIdent, InvalidIdentChar, InvalidAbsPath, InvalidRelPath, InvalidProtoPath, OutOfMemory }

export class ParseErrorInfo {
    err_kind: ParseError,
    loc: Loc,
}

export class PureParser {
    allocator: std.mem.Allocator,
    tokenizer: Tokenizer,
    syntax: Syntax,
    last_error_loc: Loc,
    fn init(allocator: std.mem.Allocator, input: &[]u8): PureParser;
    fn currentLoc(_: PureParser): Loc;
    fn parseFile(_: PureParser): !FileDescriptor;
    fn parseImportAfterKeyword(_: PureParser): !Import;
    fn nextFullIdent(_: PureParser): ![]u8;
    fn nextTypePath(_: PureParser): !ProtobufPath;
    fn parseOptionName(_: PureParser): !ProtobufOptionName;
    fn parseOptionAfterKeyword(_: PureParser): !ProtobufOption;
    fn parseInlineOptions(_: PureParser, out: &mut std.ArrayListUnmanaged(ProtobufOption)): !void;
    fn parseConstant(_: PureParser): !ProtobufConstant;
    fn parseConstantMessage(_: PureParser, open: u8, close: u8): !ProtobufConstantMessage;
    fn parseConstantMessageFieldName(_: PureParser): !ConstantMessageFieldName;
    fn parseMessageAfterKeyword(_: PureParser): !ProtoMessage;
    fn parseOneOfAfterKeyword(_: PureParser): !OneOf;
    fn parseField(_: PureParser, in_oneof: bool): !Field;
    fn parseFieldType(_: PureParser): !FieldType;
    fn parseFieldNumber(_: PureParser): !i32;
    fn parseSignedI32(_: PureParser): !i32;
    fn parseEnumAfterKeyword(_: PureParser): !Enumeration;
    fn parseReservedAfterKeyword(_: PureParser, nums: &mut std.ArrayListUnmanaged(RangeInclusive), names: &mut std.ArrayListUnmanaged([]u8)): !void;
    fn parseExtensionRangesAfterKeyword(_: PureParser, ranges: &mut std.ArrayListUnmanaged(RangeInclusive)): !void;
    fn parseExtendAfterKeyword(_: PureParser, out: &mut std.ArrayListUnmanaged(Extension)): !void;
    fn parseServiceAfterKeyword(_: PureParser): !Service;
    fn parseRpcAfterKeyword(_: PureParser): !Method;
}

export fn scalarFieldTypeFromName(name: &[]u8): FieldTypeTag?;
export fn parseProtoFile(allocator: std.mem.Allocator, input: &[]u8): !FileDescriptor;
export error ResolveError { TypeNotFound, ExpectedMessageType, ExpectedEnumType, DuplicateSymbol, InvalidTypePath, OutOfMemory }

export enum ResolvedSymbolKind {
    ProtoMessage,
    Enum
}

export class ResolvedSymbol {
    kind: ResolvedSymbolKind,
    full_name: []u8,
    file_index: usize,
    fn deinit(_: ResolvedSymbol, allocator: std.mem.Allocator);
    fn toFieldDescriptorType(_: ResolvedSymbol): FieldDescriptorType;
}

export class TypeResolver {
    allocator: std.mem.Allocator,
    symbols: std.ArrayListUnmanaged(ResolvedSymbol),
    fn init(allocator: std.mem.Allocator): TypeResolver;
    fn deinit(_: TypeResolver);
    fn registerFile(_: TypeResolver, fd: FileDescriptor, file_index: usize): !void;
    fn registerEnum(_: TypeResolver, scope: &[]u8, en: Enumeration, file_index: usize): !void;
    fn registerMessage(_: TypeResolver, scope: &[]u8, msg: ProtoMessage, file_index: usize): !void;
    fn findExact(_: TypeResolver, abs_name: &[]u8): ResolvedSymbol?;
    fn resolve(_: TypeResolver, current_scope: &[]u8, ref_path: ProtobufPath): !ResolvedSymbol;
    fn resolveMessage(_: TypeResolver, current_scope: &[]u8, ref_path: ProtobufPath): !ResolvedSymbol;
    fn resolveEnum(_: TypeResolver, current_scope: &[]u8, ref_path: ProtobufPath): !ResolvedSymbol;
    fn symbolCount(_: TypeResolver): usize;
}

export fn joinScope(allocator: std.mem.Allocator, scope: &[]u8, rel: &[]u8): ![]u8;
export fn scalarToDescriptorType(tag: FieldTypeTag): FieldDescriptorType?;
export error OptionError { InvalidOptionValue, UnknownBuiltinOption, InvalidEscapeSequence, OutOfMemory }

export fn toUninterpretedOption(allocator: std.mem.Allocator, opt: ProtobufOption): !UninterpretedOption;
export fn resolveFileOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !FileOptions;
export fn resolveMessageOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !MessageOptions;
export class ResolvedFieldOptions {
    options: FieldOptions,
    default_value: ([]u8)?,
    json_name_override: ([]u8)?,
    fn deinit(_: ResolvedFieldOptions, allocator: std.mem.Allocator);
}

export fn resolveFieldOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !ResolvedFieldOptions;
export fn resolveOneofOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !OneofOptions;
export fn resolveEnumOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !EnumOptions;
export fn resolveEnumValueOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !EnumValueOptions;
export fn resolveServiceOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !ServiceOptions;
export fn resolveMethodOptions(allocator: std.mem.Allocator, opts: &[]ProtobufOption): !MethodOptions;
export error ConvertError { TypeNotFound, ExpectedMessageType, ExpectedEnumType, DuplicateSymbol, InvalidTypePath, InvalidOptionValue, UnknownBuiltinOption, InvalidEscapeSequence, Proto3EnumMustStartWithZero, DuplicateEnumValueWithoutAllowAlias, DuplicateFieldNumber, DuplicateFieldName, ReservedFieldNumberUsed, ReservedFieldNameUsed, OutOfMemory }

export class Converter {
    allocator: std.mem.Allocator,
    resolver: &TypeResolver,
    syntax: Syntax,
    fn init(allocator: std.mem.Allocator, resolver: &TypeResolver, syntax: Syntax): Converter;
    fn convertFile(_: Converter, file_name: &[]u8, fd: FileDescriptor): !FileDescriptorProto;
    fn convertEnum(_: Converter, en: Enumeration): !EnumDescriptorProto;
    fn convertMessage(_: Converter, parent_scope: &[]u8, msg: ProtoMessage): !DescriptorProto;
    fn validateFieldAgainstMessage(_: Converter, msg: ProtoMessage, f: Field): !void;
    fn buildSyntheticField(_: Converter, scope: &[]u8, name: &[]u8, number: i32, fty: FieldType): !FieldDescriptorProto;
    fn convertRegularField(_: Converter, scope: &[]u8, f: Field, oneof_index: i32?, proto3_optional: bool): !FieldDescriptorProto;
    fn convertExtension(_: Converter, scope: &[]u8, ext: Extension): !FieldDescriptorProto;
    fn convertService(_: Converter, scope: &[]u8, svc: Service): !ServiceDescriptorProto;
}

export enum WhichParser {
    Pure,
    Protoc
}

export class ProtoSource {
    path: &[]u8,
    content: &[]u8,
}

export class ParsedAndTypechecked {
    relative_paths: std.ArrayListUnmanaged(ProtoPath),
    file_descriptors: std.ArrayListUnmanaged(FileDescriptorProto),
    fn empty(): ParsedAndTypechecked;
    fn deinit(_: ParsedAndTypechecked, allocator: std.mem.Allocator);
    fn intoFileDescriptorSet(_: ParsedAndTypechecked, allocator: std.mem.Allocator): FileDescriptorSet;
}

export class Parser {
    allocator: std.mem.Allocator,
    which_parser: WhichParser,
    includes: std.ArrayListUnmanaged([]u8),
    inputs: std.ArrayListUnmanaged([]u8),
    in_memory_sources: std.ArrayListUnmanaged(OwnedProtoSource),
    protoc_path_override: ([]u8)?,
    protoc_extra_args: std.ArrayListUnmanaged([]u8),
    capture_stderr: bool,
    fn init(allocator: std.mem.Allocator): Parser;
    fn deinit(_: Parser);
    fn pure(_: Parser): &mut Parser;
    fn protoc(_: Parser): &mut Parser;
    fn include(_: Parser, dir: &[]u8): *Parser!;
    fn input(_: Parser, file_path: &[]u8): *Parser!;
    fn addSource(_: Parser, path: &[]u8, content: &[]u8): *Parser!;
    fn protocPath(_: Parser, path: &[]u8): *Parser!;
    fn protocExtraArg(_: Parser, arg: &[]u8): *Parser!;
    fn setCaptureStderr(_: Parser): &mut Parser;
    fn parseAndTypecheckInMemory(_: Parser): !ParsedAndTypechecked;
    fn fileDescriptorSetInMemory(_: Parser): !FileDescriptorSet;
    fn buildProtocArgs(_: Parser, descriptor_set_out: &[]u8): !std.ArrayListUnmanaged([]u8);
}

export class OwnedProtoSource {
    path: []u8,
    content: []u8,
    fn deinit(_: OwnedProtoSource, allocator: std.mem.Allocator);
}

export fn parseAndTypecheckSources(allocator: std.mem.Allocator, sources: &[]ProtoSource): !ParsedAndTypechecked;
export fn parseSingleProto(allocator: std.mem.Allocator, file_name: &[]u8, content: &[]u8): !FileDescriptorProto;
export fn parseDependencies(allocator: std.mem.Allocator, content: &[]u8): !std.ArrayListUnmanaged(ProtoPath);
