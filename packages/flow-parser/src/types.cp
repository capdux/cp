// flow-parser/src/types.cp — Core AST, Token, Comment, Location, Error, and ParserOptions types
const std = @import("std");

import { ManagedVec } from "cap:col";

pub err FlowParserError {
    InvalidFlowOption,
    InvalidSourceType,
    SyntaxError,
    UnexpectedToken,
    UnexpectedEOF,
    UnknownNodeType,
    MissingParent,
    ChildNotFound,
    InvalidMutation,
    IndexOutOfBounds,
    InvalidRootResult,
    InvalidBinaryBuffer,
    UnsupportedNodeKind,
    OutOfMemory,
}

pub struct Position {
    pub line: u32 = 1,
    pub column: u32 = 0,

    pub static fn init(line: u32, column: u32): Position {
        return Position{ line: line, column: column };
    }

    pub static fn default(): Position {
        return Position{ line: 1, column: 0 };
    }

    pub fn eql(other: Position): bool {
        return _.line == other.line && _.column == other.column;
    }
}

pub struct SourceLocation {
    pub start: Position = Position{ line: 1, column: 0 },
    pub end: Position = Position{ line: 1, column: 0 },
    pub source: ([]const u8)? = null,

    pub static fn init(start: Position, end: Position, source: ([]const u8)?): SourceLocation {
        return SourceLocation{ start: start, end: end, source: source };
    }

    pub static fn default(): SourceLocation {
        return SourceLocation{
            start: Position.default(),
            end: Position.default(),
            source: null,
        };
    }

    pub fn span(other: SourceLocation): SourceLocation {
        return SourceLocation{
            start: _.start,
            end: other.end,
            source: _.source,
        };
    }
}

pub struct Range {
    pub start: u32 = 0,
    pub end: u32 = 0,

    pub static fn init(start: u32, end: u32): Range {
        return Range{ start: start, end: end };
    }

    pub fn len(): u32 {
        if (_.end >= _.start) return _.end - _.start;
        return 0;
    }

    pub fn eql(other: Range): bool {
        return _.start == other.start && _.end == other.end;
    }
}

pub enum CommentType {
    Block,
    Line,

    pub fn name(): []const u8 {
        return switch (_) {
            .Block => "Block",
            .Line => "Line",
        };
    }

    pub fn babelName(): []const u8 {
        return switch (_) {
            .Block => "CommentBlock",
            .Line => "CommentLine",
        };
    }
}

pub struct Comment {
    pub kind: CommentType = .Line,
    pub value: []const u8 = "",
    pub loc: SourceLocation = SourceLocation.default(),
    pub range: Range = Range{ start: 0, end: 0 },
    pub start: u32 = 0,
    pub end: u32 = 0,

    pub static fn init(kind: CommentType, value: []const u8, loc: SourceLocation, range: Range): Comment {
        return Comment{
            kind: kind,
            value: value,
            loc: loc,
            range: range,
            start: range.start,
            end: range.end,
        };
    }
}

pub enum TokenType {
    Boolean,
    Identifier,
    Keyword,
    Null,
    Numeric,
    BigInt,
    Punctuator,
    String,
    RegularExpression,
    Template,
    JSXText,

    pub fn name(): []const u8 {
        return switch (_) {
            .Boolean => "Boolean",
            .Identifier => "Identifier",
            .Keyword => "Keyword",
            .Null => "Null",
            .Numeric => "Numeric",
            .BigInt => "BigInt",
            .Punctuator => "Punctuator",
            .String => "String",
            .RegularExpression => "RegularExpression",
            .Template => "Template",
            .JSXText => "JSXText",
        };
    }

    pub static fn fromIndex(idx: u32): TokenType {
        return switch (idx) {
            0 => .Boolean,
            1 => .Identifier,
            2 => .Keyword,
            3 => .Null,
            4 => .Numeric,
            5 => .BigInt,
            6 => .Punctuator,
            7 => .String,
            8 => .RegularExpression,
            9 => .Template,
            10 => .JSXText,
            else => .Punctuator,
        };
    }
}

pub struct Token {
    pub kind: TokenType = .Punctuator,
    pub value: []const u8 = "",
    pub raw: []const u8 = "",
    pub loc: SourceLocation = SourceLocation.default(),
    pub range: Range = Range{ start: 0, end: 0 },
    pub lineTerminatorBefore: bool = false,

    pub static fn init(
        kind: TokenType,
        value: []const u8,
        raw: []const u8,
        loc: SourceLocation,
        range: Range,
        lineTerminatorBefore: bool,
    ): Token {
        return Token{
            kind: kind,
            value: value,
            raw: raw,
            loc: loc,
            range: range,
            lineTerminatorBefore: lineTerminatorBefore,
        };
    }
}

pub struct ParseError {
    pub message: []const u8 = "",
    pub loc: SourceLocation = SourceLocation.default(),
    pub range: Range = Range{ start: 0, end: 0 },

    pub static fn init(message: []const u8, loc: SourceLocation, range: Range): ParseError {
        return ParseError{
            message: message,
            loc: loc,
            range: range,
        };
    }
}

pub struct SyntaxErrorInfo {
    pub message: []const u8 = "",
    pub line: u32 = 1,
    pub column: u32 = 0,
}

pub enum FlowOption {
    all,
    detect,

    pub fn name(): []const u8 {
        return switch (_) {
            .all => "all",
            .detect => "detect",
        };
    }
}

pub enum SourceType {
    script,
    module,
    unambiguous,

    pub fn name(): []const u8 {
        return switch (_) {
            .script => "script",
            .module => "module",
            .unambiguous => "unambiguous",
        };
    }
}

pub enum ReactRuntimeTarget {
    v18,
    v19,

    pub fn name(): []const u8 {
        return switch (_) {
            .v18 => "18",
            .v19 => "19",
        };
    }
}

pub struct TransformOptions {
    pub enumRuntimeModule: []const u8 = "flow-enums-runtime",
    pub useCustomEnumRuntime: bool = false,
    pub customEnumRuntimeIdent: []const u8 = "",
    pub componentImportReact: bool = true,
    pub reactRuntimeTarget: ReactRuntimeTarget = .v19,
}

pub struct ParserOptions {
    pub allowReturnOutsideFunction: bool = false,
    pub babel: bool = false,
    pub flow: FlowOption = .detect,
    pub enableExperimentalComponentSyntax: bool = true,
    pub enableExperimentalFlowMatchSyntax: bool = true,
    pub enableExperimentalFlowRecordSyntax: bool = true,
    pub enableRecords: bool = true,
    pub enableEnums: bool = true,
    pub enableExperimentalDecorators: bool = true,
    pub enableTypes: bool = false,
    pub enableTypesPragmaDetection: bool = false,
    pub reactRuntimeTarget: ReactRuntimeTarget = .v19,
    pub sourceFilename: ([]const u8)? = null,
    pub sourceType: SourceType? = null,
    pub throwOnParseErrors: bool = false,
    pub tokens: bool = false,
    pub transformOptions: TransformOptions = TransformOptions{},
}

pub const PARSER_OPTIONS_KEYS: [12][]const u8 = .{
    "allowReturnOutsideFunction",
    "babel",
    "flow",
    "enableExperimentalComponentSyntax",
    "enableExperimentalFlowMatchSyntax",
    "enableExperimentalFlowRecordSyntax",
    "reactRuntimeTarget",
    "sourceFilename",
    "sourceType",
    "throwOnParseErrors",
    "tokens",
    "transformOptions",
};

pub fn isParserOptionKey(key: []const u8): bool {
    for (k of PARSER_OPTIONS_KEYS) {
        if (std.mem.eql(u8, k, key)) return true;
    }
    return false;
}

pub fn normalizeParserOptions(opts: ParserOptions?): ParserOptions {
    let options = ParserOptions{};
    if (o := opts) {
        options = o;
    }
    if (st := options.sourceType) {
        if (st == .unambiguous) {
            options.sourceType = null;
        }
    }
    if (options.sourceType == null) {
        if (fname := options.sourceFilename) {
            if (std.mem.endsWith(u8, fname, ".mjs") || std.mem.endsWith(u8, fname, ".mts")) {
                options.sourceType = .module;
            }
        }
    }
    options.enableRecords = options.enableExperimentalFlowRecordSyntax;
    if (options.flow == .all) {
        options.enableTypes = true;
        options.enableTypesPragmaDetection = false;
    } else {
        options.enableTypes = false;
        options.enableTypesPragmaDetection = true;
    }
    return options;
}

pub enum LiteralKind {
    none,
    string,
    numeric,
    boolean,
    null_,
    regexp,
    bigint,

    pub fn name(): []const u8 {
        return switch (_) {
            .none => "",
            .string => "string",
            .numeric => "numeric",
            .boolean => "boolean",
            .null_ => "null",
            .regexp => "regexp",
            .bigint => "bigint",
        };
    }
}

pub enum NodeKind {
    AbstractMethodDefinition,
    AbstractPropertyDefinition,
    AnyTypeAnnotation,
    ArrayExpression,
    ArrayPattern,
    ArrayTypeAnnotation,
    ArrowFunctionExpression,
    AsConstExpression,
    AsExpression,
    AssignmentExpression,
    AssignmentPattern,
    AwaitExpression,
    BigIntLiteralTypeAnnotation,
    BigIntTypeAnnotation,
    BinaryExpression,
    BlockStatement,
    BooleanLiteralTypeAnnotation,
    BooleanTypeAnnotation,
    BreakStatement,
    CallExpression,
    CatchClause,
    ChainExpression,
    ClassBody,
    ClassDeclaration,
    ClassExpression,
    ClassImplements,
    ComponentDeclaration,
    ComponentParameter,
    ComponentTypeAnnotation,
    ComponentTypeParameter,
    ConditionalExpression,
    ConditionalTypeAnnotation,
    ConstructorTypeAnnotation,
    ContinueStatement,
    DebuggerStatement,
    DeclareClass,
    DeclareClassExtendsCall,
    DeclareComponent,
    DeclareEnum,
    DeclareExportAllDeclaration,
    DeclareExportDeclaration,
    DeclareFunction,
    DeclareHook,
    DeclareInterface,
    DeclareMethodDefinition,
    DeclareModule,
    DeclareModuleExports,
    DeclareNamespace,
    DeclareOpaqueType,
    DeclareTypeAlias,
    DeclareVariable,
    DeclaredPredicate,
    Decorator,
    DoWhileStatement,
    EmptyStatement,
    EmptyTypeAnnotation,
    EnumBigIntMember,
    EnumBody,
    EnumBooleanMember,
    EnumDeclaration,
    EnumDefaultedMember,
    EnumNumberMember,
    EnumStringMember,
    ExistsTypeAnnotation,
    ExportAllDeclaration,
    ExportAssignment,
    ExportDefaultDeclaration,
    ExportNamedDeclaration,
    ExportNamespaceSpecifier,
    ExportSpecifier,
    ExpressionStatement,
    ExternalModuleReference,
    ForInStatement,
    ForOfStatement,
    ForStatement,
    FunctionDeclaration,
    FunctionExpression,
    FunctionTypeAnnotation,
    FunctionTypeParam,
    GenericTypeAnnotation,
    HookDeclaration,
    HookTypeAnnotation,
    Identifier,
    IfStatement,
    ImportAttribute,
    ImportDeclaration,
    ImportDefaultSpecifier,
    ImportEqualsDeclaration,
    ImportExpression,
    ImportNamespaceSpecifier,
    ImportSpecifier,
    ImportType,
    IndexedAccessType,
    InferTypeAnnotation,
    InferredPredicate,
    InterfaceDeclaration,
    InterfaceExtends,
    InterfaceTypeAnnotation,
    InterpreterDirective,
    IntersectionTypeAnnotation,
    JSXAttribute,
    JSXClosingElement,
    JSXClosingFragment,
    JSXElement,
    JSXEmptyExpression,
    JSXExpressionContainer,
    JSXFragment,
    JSXIdentifier,
    JSXMemberExpression,
    JSXNamespacedName,
    JSXOpeningElement,
    JSXOpeningFragment,
    JSXSpreadAttribute,
    JSXSpreadChild,
    JSXText,
    KeyofTypeAnnotation,
    LabeledStatement,
    Literal,
    LogicalExpression,
    MatchArrayPattern,
    MatchAsPattern,
    MatchBindingPattern,
    MatchExpression,
    MatchExpressionCase,
    MatchIdentifierPattern,
    MatchInstanceObjectPattern,
    MatchInstancePattern,
    MatchLiteralPattern,
    MatchMemberPattern,
    MatchObjectPattern,
    MatchObjectPatternProperty,
    MatchOrPattern,
    MatchRestPattern,
    MatchStatement,
    MatchStatementCase,
    MatchUnaryPattern,
    MatchWildcardPattern,
    MemberExpression,
    MetaProperty,
    MethodDefinition,
    MixedTypeAnnotation,
    NamespaceExportDeclaration,
    NeverTypeAnnotation,
    NewExpression,
    NonNullExpression,
    NullLiteralTypeAnnotation,
    NullableTypeAnnotation,
    NumberLiteralTypeAnnotation,
    NumberTypeAnnotation,
    ObjectExpression,
    ObjectPattern,
    ObjectTypeAnnotation,
    ObjectTypeCallProperty,
    ObjectTypeIndexer,
    ObjectTypeInternalSlot,
    ObjectTypeMappedTypeProperty,
    ObjectTypePrivateField,
    ObjectTypeProperty,
    ObjectTypeSpreadProperty,
    OpaqueType,
    OptionalCallExpression,
    OptionalIndexedAccessType,
    OptionalMemberExpression,
    ParameterProperty,
    PrivateIdentifier,
    Program,
    Property,
    PropertyDefinition,
    QualifiedTypeIdentifier,
    QualifiedTypeofIdentifier,
    RecordDeclaration,
    RecordDeclarationBody,
    RecordDeclarationImplements,
    RecordDeclarationProperty,
    RecordDeclarationStaticProperty,
    RecordExpression,
    RecordExpressionProperties,
    RestElement,
    ReturnStatement,
    SatisfiesExpression,
    SequenceExpression,
    SpreadElement,
    StaticBlock,
    StringLiteralTypeAnnotation,
    StringTypeAnnotation,
    Super,
    SwitchCase,
    SwitchStatement,
    SymbolTypeAnnotation,
    TaggedTemplateExpression,
    TemplateElement,
    TemplateLiteral,
    TemplateLiteralTypeAnnotation,
    ThisExpression,
    ThisTypeAnnotation,
    ThrowStatement,
    TryStatement,
    TupleTypeAnnotation,
    TupleTypeElement,
    TupleTypeLabeledElement,
    TupleTypeSpreadElement,
    TypeAlias,
    TypeAnnotation,
    TypeCastExpression,
    TypeOperator,
    TypeParameter,
    TypeParameterDeclaration,
    TypeParameterInstantiation,
    TypePredicate,
    TypeofTypeAnnotation,
    UnaryExpression,
    UndefinedTypeAnnotation,
    UnionTypeAnnotation,
    UnknownTypeAnnotation,
    UpdateExpression,
    VariableDeclaration,
    VariableDeclarator,
    Variance,
    VoidTypeAnnotation,
    WhileStatement,
    WithStatement,
    YieldExpression,

    pub fn name(): []const u8 {
        return @tagName(_);
    }

    pub static fn fromName(str: []const u8): NodeKind? {
        return std.meta.stringToEnum(NodeKind, str);
    }

    pub fn id(): u16 {
        return @intFromEnum(_);
    }

    pub static fn fromId(val: u16): NodeKind? {
        const names = @typeInfo(NodeKind).@"enum".field_names;
        if (val >= names.len) return null;
        return @enumFromInt(val);
    }
}

pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const FLAG_COMPUTED: u32 = 1 << 2;
pub const FLAG_SHORTHAND: u32 = 1 << 3;
pub const FLAG_METHOD: u32 = 1 << 4;
pub const FLAG_OPTIONAL: u32 = 1 << 5;
pub const FLAG_PREFIX: u32 = 1 << 6;
pub const FLAG_STATIC: u32 = 1 << 7;
pub const FLAG_EXACT: u32 = 1 << 8;
pub const FLAG_INEXACT: u32 = 1 << 9;
pub const FLAG_DEFINITE: u32 = 1 << 10;
pub const FLAG_DECLARE: u32 = 1 << 11;
pub const FLAG_EXPRESSION: u32 = 1 << 12;
pub const FLAG_TRAILING_COMMA: u32 = 1 << 13;
pub const FLAG_SELF_CLOSING: u32 = 1 << 14;
pub const FLAG_TAIL: u32 = 1 << 15;
pub const FLAG_DELEGATE: u32 = 1 << 16;
pub const FLAG_HAS_UNKNOWN_MEMBERS: u32 = 1 << 17;
pub const FLAG_PROTO: u32 = 1 << 18;
pub const FLAG_AWAIT: u32 = 1 << 19;
pub const FLAG_PURE: u32 = 1 << 20;

pub struct ChildSlot {
    pub key: []const u8,
    pub isList: bool = false,
    pub single: (*AstNode)? = null,
    pub list: std.ArrayListUnmanaged(*AstNode) = std.ArrayListUnmanaged(*AstNode).empty,
}

pub struct AstNode {
    pub kind: NodeKind,
    pub loc: SourceLocation = SourceLocation.default(),
    pub range: Range = Range{ start: 0, end: 0 },
    pub parent: (*AstNode)? = null,
    pub name: []const u8 = "",
    pub raw: []const u8 = "",
    pub strValue: []const u8 = "",
    pub numValue: f64 = 0.0,
    pub boolValue: bool = false,
    pub literalKind: LiteralKind = .none,
    pub operator: []const u8 = "",
    pub kindStr: []const u8 = "",
    pub importKind: []const u8 = "value",
    pub exportKind: []const u8 = "value",
    pub explicitType: []const u8 = "",
    pub regexPattern: []const u8 = "",
    pub regexFlags: []const u8 = "",
    pub flags: u32 = 0,
    pub slots: std.ArrayListUnmanaged(ChildSlot) = std.ArrayListUnmanaged(ChildSlot).empty,
    pub comments: std.ArrayListUnmanaged(Comment) = std.ArrayListUnmanaged(Comment).empty,

    pub static fn create(alloc: std.mem.Allocator, kind: NodeKind): !*AstNode {
        let node = try unsafe { alloc.create(AstNode) };
        node.* = AstNode{ kind: kind };
        return node;
    }

    pub static fn createWithLoc(alloc: std.mem.Allocator, kind: NodeKind, loc: SourceLocation, range: Range): !*AstNode {
        let node = try unsafe { alloc.create(AstNode) };
        node.* = AstNode{
            kind: kind,
            loc: loc,
            range: range,
        };
        return node;
    }

    pub fn typeName(): []const u8 {
        return @tagName(_.kind);
    }

    pub fn isType(k: NodeKind): bool {
        return _.kind == k;
    }

    pub fn getFlag(bit: u32): bool {
        return (_.flags & bit) != 0;
    }

    pub fn setFlag(*_, bit: u32, val: bool) {
        if (val) {
            _.flags |= bit;
        } else {
            _.flags &= ~bit;
        }
    }

    pub fn hasKey(key: []const u8): bool {
        for (slot of _.slots.items) {
            if (std.mem.eql(u8, slot.key, key)) return true;
        }
        return false;
    }

    pub fn removeKey(*_, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (std.mem.eql(u8, _.slots.items[i].key, key)) {
                * = _.slots.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn getChild(key: []const u8): (*AstNode)? {
        for (slot of _.slots.items) {
            if (!slot.isList && std.mem.eql(u8, slot.key, key)) {
                return slot.single;
            }
        }
        return null;
    }

    pub fn setChild(*_, alloc: std.mem.Allocator, key: []const u8, child: (*AstNode)?): !void {
        if (c := child) {
            c.parent = _;
        }
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (std.mem.eql(u8, _.slots.items[i].key, key)) {
                _.slots.items[i].isList = false;
                _.slots.items[i].single = child;
                return;
            }
            i += 1;
        }
        try _.slots.append(alloc, ChildSlot{
            key: key,
            isList: false,
            single: child,
        });
    }

    pub fn getChildList(key: []const u8): []*AstNode {
        for (slot of _.slots.items) {
            if (slot.isList && std.mem.eql(u8, slot.key, key)) {
                return slot.list.items;
            }
        }
        return &.{};
    }

    pub fn setChildList(*_, alloc: std.mem.Allocator, key: []const u8, items: []const *AstNode): !void {
        let list = ManagedVec<*AstNode>.init(alloc);
        for (item of items) {
            item.parent = _;
            try list.push(item);
        }
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (std.mem.eql(u8, _.slots.items[i].key, key)) {
                _.slots.items[i].isList = true;
                _.slots.items[i].single = null;
                _.slots.items[i].list = list;
                return;
            }
            i += 1;
        }
        try _.slots.append(alloc, ChildSlot{
            key: key,
            isList: true,
            list: list,
        });
    }

    pub fn appendChild(*_, alloc: std.mem.Allocator, key: []const u8, child: *AstNode): !void {
        child.parent = _;
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (std.mem.eql(u8, _.slots.items[i].key, key)) {
                _.slots.items[i].isList = true;
                try _.slots.items[i].list.push(child);
                return;
            }
            i += 1;
        }
        let list = ManagedVec<*AstNode>.init(alloc);
        try list.push(child);
        try _.slots.append(alloc, ChildSlot{
            key: key,
            isList: true,
            list: list,
        });
    }

    pub fn ensureChildList(*_, alloc: std.mem.Allocator, key: []const u8): !void {
        for (slot of _.slots.items) {
            if (std.mem.eql(u8, slot.key, key)) return;
        }
        try _.slots.append(alloc, ChildSlot{
            key: key,
            isList: true,
        });
    }

    pub fn isListSlot(key: []const u8): bool {
        for (slot of _.slots.items) {
            if (std.mem.eql(u8, slot.key, key)) return slot.isList;
        }
        return false;
    }
}

pub struct ParseResult {
    pub arena: std.heap.ArenaAllocator,
    pub program: *AstNode,
    pub comments: []Comment = &.{},
    pub tokens: []Token = &.{},
    pub errors: []ParseError = &.{},
    pub sourceType: SourceType = .script,
    pub hasFlowPragma: bool = false,

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn hasErrors(): bool {
        return _.errors.len > 0;
    }

    pub fn body(): []*AstNode {
        return _.program.getChildList("body");
    }
}
