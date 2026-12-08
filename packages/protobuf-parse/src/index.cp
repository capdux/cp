// Source: crates.io/protobuf-parse@3.7.2 (https://github.com/stepancheg/rust-protobuf/tree/master/protobuf-parse/, MIT) | Upstream LOC: 5693 -> CP LOC: 5215 (91.6%)
//
// Pure CP parser and typechecker for Protocol Buffers (.proto) files (proto2 & proto3).
// Ported 1:1 from `crates.io/protobuf-parse@3.7.2`:
// - `case_convert.cp`:    `camelCase`, `jsonName`, `snakeCase`, `mapEntryMessageName`, `syntheticOneofName`
// - `ident.cp`:           `ProtobufIdent`, `ProtobufAbsPath`, `ProtobufRelPath`, `ProtobufPath`, `ProtoPath`, `stripIncludePrefix`
// - `lexer.cp`:           `Loc`, `TokenKind`, `Token`, `StrLit`, `Tokenizer`, `formatProtobufFloat`
// - `model.cp`:           Complete `.proto` AST (`FileDescriptor`, `ProtoMessage`, `Field`, `OneOf`, `Enumeration`, `Service`, `ProtobufConstant`, `ProtobufOption`)
// - `descriptor.cp`:      `FileDescriptorSet`, `FileDescriptorProto`, `DescriptorProto`, `FieldDescriptorProto`, `EnumDescriptorProto`, `ServiceDescriptorProto`, `*Options`
// - `pure_parser.cp`:     Recursive-descent `.proto` parser (`PureParser`, `parseProtoFile`)
// - `type_resolver.cp`:   Lexical scope & symbol table resolver (`TypeResolver`, `ResolvedSymbol`)
// - `option_resolver.cp`: Builtin & uninterpreted option resolution (`resolveFileOptions`, `resolveFieldOptions`, ...)
// - `convert.cp`:         AST-to-FileDescriptorProto converter (`Converter`)
// - `parser.cp`:          High-level `Parser` builder, `parseSingleProto`, `parseAndTypecheckSources`, `parseDependencies`

export {
    camelCase,
    jsonName,
    snakeCase,
    isIdentStart,
    isIdentContinue,
    isValidIdent,
    mapEntryMessageName,
    syntheticOneofName,
} from "./case_convert.cp";

export {
    PathError,
    ProtobufIdent,
    ProtobufRelPath,
    SplitRelResult,
    SplitLastResult,
    ProtobufAbsPath,
    ProtobufPathKind,
    ProtobufPath,
    ProtoPath,
    stripIncludePrefix,
} from "./ident.cp";

export {
    LexerError,
    Loc,
    TokenKind,
    StrLit,
    formatProtobufFloat,
    Token,
    Tokenizer,
} from "./lexer.cp";

export {
    RangeInclusive,
    Syntax,
    Rule,
    ImportVis,
    Import,
    AnyTypeUrl,
    ConstantMessageFieldNameTag,
    ConstantMessageFieldName,
    ConstantMessageEntry,
    ProtobufConstantMessage,
    ProtobufConstantTag,
    ProtobufConstant,
    OptionNamePart,
    ProtobufOptionName,
    ProtobufOption,
    FieldTypeTag,
    MapFieldType,
    Group,
    FieldType,
    Field,
    OneOf,
    EnumValue,
    Enumeration,
    Extension,
    ProtoMessage,
    Method,
    Service,
    FileDescriptor,
} from "./model.cp";

export {
    FieldDescriptorType,
    FieldDescriptorLabel,
    OptimizeMode,
    FieldCType,
    FieldJsType,
    IdempotencyLevel,
    UninterpretedOptionNamePart,
    UninterpretedOption,
    FileOptions,
    MessageOptions,
    FieldOptions,
    OneofOptions,
    EnumOptions,
    EnumValueOptions,
    ServiceOptions,
    MethodOptions,
    DescriptorRange,
    FieldDescriptorProto,
    OneofDescriptorProto,
    EnumValueDescriptorProto,
    EnumDescriptorProto,
    DescriptorProto,
    MethodDescriptorProto,
    ServiceDescriptorProto,
    FileDescriptorProto,
    FileDescriptorSet,
} from "./descriptor.cp";

export {
    MAX_FIELD_NUMBER,
    RESERVED_RANGE_START,
    RESERVED_RANGE_END,
    ParseError,
    ParseErrorInfo,
    PureParser,
    scalarFieldTypeFromName,
    parseProtoFile,
} from "./pure_parser.cp";

export {
    ResolveError,
    ResolvedSymbolKind,
    ResolvedSymbol,
    TypeResolver,
    joinScope,
    scalarToDescriptorType,
} from "./type_resolver.cp";

export {
    OptionError,
    toUninterpretedOption,
    resolveFileOptions,
    resolveMessageOptions,
    ResolvedFieldOptions,
    resolveFieldOptions,
    resolveOneofOptions,
    resolveEnumOptions,
    resolveEnumValueOptions,
    resolveServiceOptions,
    resolveMethodOptions,
} from "./option_resolver.cp";

export {
    ConvertError,
    Converter,
} from "./convert.cp";

export {
    WhichParser,
    ProtoSource,
    ParsedAndTypechecked,
    Parser,
    OwnedProtoSource,
    parseAndTypecheckSources,
    parseSingleProto,
    parseDependencies,
} from "./parser.cp";
