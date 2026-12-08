// TypeScript SyntaxKind enumeration, compiler/manipulation flags, and token/node classification helpers.
import { strEq } from "cap:ascii";
const std = @import("std");

/// Complete TypeScript AST & Token SyntaxKind enumeration mirroring ts-morph / TypeScript 6.x.
pub enum SyntaxKind(u16) {
    Unknown = 0,
    EndOfFileToken = 1,
    SingleLineCommentTrivia = 2,
    MultiLineCommentTrivia = 3,
    NewLineTrivia = 4,
    WhitespaceTrivia = 5,
    ShebangTrivia = 6,
    ConflictMarkerTrivia = 7,
    NonTextFileMarkerTrivia = 8,

    // Literals
    NumericLiteral = 9,
    BigIntLiteral = 10,
    StringLiteral = 11,
    JsxText = 12,
    JsxTextAllWhiteSpaces = 13,
    RegularExpressionLiteral = 14,
    NoSubstitutionTemplateLiteral = 15,

    // Pseudo-literals
    TemplateHead = 16,
    TemplateMiddle = 17,
    TemplateTail = 18,

    // Punctuation
    OpenBraceToken = 19,
    CloseBraceToken = 20,
    OpenParenToken = 21,
    CloseParenToken = 22,
    OpenBracketToken = 23,
    CloseBracketToken = 24,
    DotToken = 25,
    DotDotDotToken = 26,
    SemicolonToken = 27,
    CommaToken = 28,
    QuestionDotToken = 29,
    LessThanToken = 30,
    LessThanSlashToken = 31,
    GreaterThanToken = 32,
    LessThanEqualsToken = 33,
    GreaterThanEqualsToken = 34,
    EqualsEqualsToken = 35,
    ExclamationEqualsToken = 36,
    EqualsEqualsEqualsToken = 37,
    ExclamationEqualsEqualsToken = 38,
    EqualsGreaterThanToken = 39,
    PlusToken = 40,
    MinusToken = 41,
    AsteriskToken = 42,
    AsteriskAsteriskToken = 43,
    SlashToken = 44,
    PercentToken = 45,
    PlusPlusToken = 46,
    MinusMinusToken = 47,
    LessThanLessThanToken = 48,
    GreaterThanGreaterThanToken = 49,
    GreaterThanGreaterThanGreaterThanToken = 50,
    AmpersandToken = 51,
    BarToken = 52,
    CaretToken = 53,
    ExclamationToken = 54,
    TildeToken = 55,
    AmpersandAmpersandToken = 56,
    BarBarToken = 57,
    QuestionToken = 58,
    ColonToken = 59,
    AtToken = 60,
    QuestionQuestionToken = 61,
    BacktickToken = 62,
    HashToken = 63,

    // Assignments
    EqualsToken = 64,
    PlusEqualsToken = 65,
    MinusEqualsToken = 66,
    AsteriskEqualsToken = 67,
    AsteriskAsteriskEqualsToken = 68,
    SlashEqualsToken = 69,
    PercentEqualsToken = 70,
    LessThanLessThanEqualsToken = 71,
    GreaterThanGreaterThanEqualsToken = 72,
    GreaterThanGreaterThanGreaterThanEqualsToken = 73,
    AmpersandEqualsToken = 74,
    BarEqualsToken = 75,
    BarBarEqualsToken = 76,
    AmpersandAmpersandEqualsToken = 77,
    QuestionQuestionEqualsToken = 78,
    CaretEqualsToken = 79,

    // Identifiers & Private Identifiers
    Identifier = 80,
    PrivateIdentifier = 81,

    // Reserved Words
    BreakKeyword = 83,
    CaseKeyword = 84,
    CatchKeyword = 85,
    ClassKeyword = 86,
    ConstKeyword = 87,
    ContinueKeyword = 88,
    DebuggerKeyword = 89,
    DefaultKeyword = 90,
    DeleteKeyword = 91,
    DoKeyword = 92,
    ElseKeyword = 93,
    EnumKeyword = 94,
    ExportKeyword = 95,
    ExtendsKeyword = 96,
    FalseKeyword = 97,
    FinallyKeyword = 98,
    ForKeyword = 99,
    FunctionKeyword = 100,
    IfKeyword = 101,
    ImportKeyword = 102,
    InKeyword = 103,
    InstanceOfKeyword = 104,
    NewKeyword = 105,
    NullKeyword = 106,
    ReturnKeyword = 107,
    SuperKeyword = 108,
    SwitchKeyword = 109,
    ThisKeyword = 110,
    ThrowKeyword = 111,
    TrueKeyword = 112,
    TryKeyword = 113,
    TypeOfKeyword = 114,
    VarKeyword = 115,
    VoidKeyword = 116,
    WhileKeyword = 117,
    WithKeyword = 118,

    // Strict mode reserved words
    ImplementsKeyword = 119,
    InterfaceKeyword = 120,
    LetKeyword = 121,
    PackageKeyword = 122,
    PrivateKeyword = 123,
    ProtectedKeyword = 124,
    PublicKeyword = 125,
    StaticKeyword = 126,
    YieldKeyword = 127,

    // Contextual keywords
    AbstractKeyword = 128,
    AccessorKeyword = 129,
    AsKeyword = 130,
    AssertsKeyword = 131,
    AssertKeyword = 132,
    AnyKeyword = 133,
    AsyncKeyword = 134,
    AwaitKeyword = 135,
    BooleanKeyword = 136,
    ConstructorKeyword = 137,
    DeclareKeyword = 138,
    GetKeyword = 139,
    InferKeyword = 140,
    IntrinsicKeyword = 141,
    IsKeyword = 142,
    KeyOfKeyword = 143,
    ModuleKeyword = 144,
    NamespaceKeyword = 145,
    NeverKeyword = 146,
    OutKeyword = 147,
    ReadonlyKeyword = 148,
    RequireKeyword = 149,
    NumberKeyword = 150,
    ObjectKeyword = 151,
    SatisfiesKeyword = 152,
    SetKeyword = 153,
    StringKeyword = 154,
    SymbolKeyword = 155,
    TypeKeyword = 156,
    UndefinedKeyword = 157,
    UniqueKeyword = 158,
    UnknownKeyword = 159,
    UsingKeyword = 160,
    FromKeyword = 161,
    GlobalKeyword = 162,
    BigIntKeyword = 163,
    OverrideKeyword = 164,
    OfKeyword = 165,
    DeferKeyword = 166,

    // Names & Signatures
    QualifiedName = 167,
    ComputedPropertyName = 168,
    TypeParameter = 169,
    Parameter = 170,
    Decorator = 171,

    // TypeMember
    PropertySignature = 172,
    PropertyDeclaration = 173,
    MethodSignature = 174,
    MethodDeclaration = 175,
    ClassStaticBlockDeclaration = 176,
    Constructor = 177,
    GetAccessor = 178,
    SetAccessor = 179,
    CallSignature = 180,
    ConstructSignature = 181,
    IndexSignature = 182,

    // Type Nodes
    TypePredicate = 183,
    TypeReference = 184,
    FunctionType = 185,
    ConstructorType = 186,
    TypeQuery = 187,
    TypeLiteral = 188,
    ArrayType = 189,
    TupleType = 190,
    OptionalType = 191,
    RestType = 192,
    UnionType = 193,
    IntersectionType = 194,
    ConditionalType = 195,
    InferType = 196,
    ParenthesizedType = 197,
    ThisType = 198,
    TypeOperator = 199,
    IndexedAccessType = 200,
    MappedType = 201,
    LiteralType = 202,
    NamedTupleMember = 203,
    TemplateLiteralType = 204,
    TemplateLiteralTypeSpan = 205,
    ImportType = 206,

    // Binding patterns
    ObjectBindingPattern = 207,
    ArrayBindingPattern = 208,
    BindingElement = 209,

    // Expressions
    ArrayLiteralExpression = 210,
    ObjectLiteralExpression = 211,
    PropertyAccessExpression = 212,
    ElementAccessExpression = 213,
    CallExpression = 214,
    NewExpression = 215,
    TaggedTemplateExpression = 216,
    TypeAssertionExpression = 217,
    ParenthesizedExpression = 218,
    FunctionExpression = 219,
    ArrowFunction = 220,
    DeleteExpression = 221,
    TypeOfExpression = 222,
    VoidExpression = 223,
    AwaitExpression = 224,
    PrefixUnaryExpression = 225,
    PostfixUnaryExpression = 226,
    BinaryExpression = 227,
    ConditionalExpression = 228,
    TemplateExpression = 229,
    YieldExpression = 230,
    SpreadElement = 231,
    ClassExpression = 232,
    OmittedExpression = 233,
    ExpressionWithTypeArguments = 234,
    AsExpression = 235,
    NonNullExpression = 236,
    MetaProperty = 237,
    SyntheticExpression = 238,
    SatisfiesExpression = 239,

    // Misc
    TemplateSpan = 240,
    SemicolonClassElement = 241,

    // Statements
    Block = 242,
    EmptyStatement = 243,
    VariableStatement = 244,
    ExpressionStatement = 245,
    IfStatement = 246,
    DoStatement = 247,
    WhileStatement = 248,
    ForStatement = 249,
    ForInStatement = 250,
    ForOfStatement = 251,
    ContinueStatement = 252,
    BreakStatement = 253,
    ReturnStatement = 254,
    WithStatement = 255,
    SwitchStatement = 256,
    LabeledStatement = 257,
    ThrowStatement = 258,
    TryStatement = 259,
    DebuggerStatement = 260,

    // Declarations
    VariableDeclaration = 261,
    VariableDeclarationList = 262,
    FunctionDeclaration = 263,
    ClassDeclaration = 264,
    InterfaceDeclaration = 265,
    TypeAliasDeclaration = 266,
    EnumDeclaration = 267,
    ModuleDeclaration = 268,
    ModuleBlock = 269,
    CaseBlock = 270,
    NamespaceExportDeclaration = 271,
    ImportEqualsDeclaration = 272,
    ImportDeclaration = 273,
    ImportClause = 274,
    NamespaceImport = 275,
    NamedImports = 276,
    ImportSpecifier = 277,
    ExportAssignment = 278,
    ExportDeclaration = 279,
    NamedExports = 280,
    NamespaceExport = 281,
    ExportSpecifier = 282,
    MissingDeclaration = 283,

    // Module references
    ExternalModuleReference = 284,

    // JSX
    JsxElement = 285,
    JsxSelfClosingElement = 286,
    JsxOpeningElement = 287,
    JsxClosingElement = 288,
    JsxFragment = 289,
    JsxOpeningFragment = 290,
    JsxClosingFragment = 291,
    JsxAttribute = 292,
    JsxAttributes = 293,
    JsxSpreadAttribute = 294,
    JsxExpression = 295,
    JsxNamespacedName = 296,

    // Clauses
    CaseClause = 297,
    DefaultClause = 298,
    HeritageClause = 299,
    CatchClause = 300,
    ImportAttributes = 301,
    ImportAttribute = 302,

    // Property assignments
    PropertyAssignment = 303,
    ShorthandPropertyAssignment = 304,
    SpreadAssignment = 305,

    // Enum
    EnumMember = 306,

    // Top-level nodes
    SourceFile = 308,
    Bundle = 309,

    // JSDoc Nodes
    JSDocTypeExpression = 312,
    JSDocNameReference = 313,
    JSDocMemberName = 314,
    JSDocAllType = 315,
    JSDocUnknownType = 316,
    JSDocNullableType = 317,
    JSDocNonNullableType = 318,
    JSDocOptionalType = 319,
    JSDocFunctionType = 320,
    JSDocVariadicType = 321,
    JSDocNamepathType = 322,
    JSDoc = 323,
    JSDocText = 324,
    JSDocTypeLiteral = 325,
    JSDocSignature = 326,
    JSDocLink = 327,
    JSDocLinkCode = 328,
    JSDocLinkPlain = 329,
    JSDocTag = 330,
    JSDocAugmentsTag = 331,
    JSDocImplementsTag = 332,
    JSDocAuthorTag = 333,
    JSDocDeprecatedTag = 334,
    JSDocClassTag = 335,
    JSDocPublicTag = 336,
    JSDocPrivateTag = 337,
    JSDocProtectedTag = 338,
    JSDocReadonlyTag = 339,
    JSDocOverrideTag = 340,
    JSDocCallbackTag = 341,
    JSDocOverloadTag = 342,
    JSDocEnumTag = 343,
    JSDocParameterTag = 344,
    JSDocReturnTag = 345,
    JSDocThisTag = 346,
    JSDocTypeTag = 347,
    JSDocTemplateTag = 348,
    JSDocTypedefTag = 349,
    JSDocSeeTag = 350,
    JSDocPropertyTag = 351,
    JSDocThrowsTag = 352,
    JSDocSatisfiesTag = 353,
    JSDocImportTag = 354,

    // Synthesized list
    SyntaxList = 355,
    NotEmittedStatement = 356,
}

/// Bitmask flags for TypeScript declaration/member modifiers.
pub struct ModifierFlags {
    pub const None: u32 = 0;
    pub const Public: u32 = 1 << 0;
    pub const Private: u32 = 1 << 1;
    pub const Protected: u32 = 1 << 2;
    pub const Readonly: u32 = 1 << 3;
    pub const Override: u32 = 1 << 4;
    pub const Export: u32 = 1 << 5;
    pub const Abstract: u32 = 1 << 6;
    pub const Ambient: u32 = 1 << 7;
    pub const Static: u32 = 1 << 8;
    pub const Accessor: u32 = 1 << 9;
    pub const Async: u32 = 1 << 10;
    pub const Default: u32 = 1 << 11;
    pub const Const: u32 = 1 << 12;
    pub const In: u32 = 1 << 13;
    pub const Out: u32 = 1 << 14;
    pub const Decorator: u32 = 1 << 15;
    pub const ExportDefault: u32 = (1 << 5) | (1 << 11);
    pub const AccessibilityModifier: u32 = (1 << 0) | (1 << 1) | (1 << 2);
    pub const ParameterPropertyModifier: u32 = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4);
}

/// Bitmask flags attached to AST nodes during parsing.
pub struct NodeFlags {
    pub const None: u32 = 0;
    pub const Let: u32 = 1 << 0;
    pub const Const: u32 = 1 << 1;
    pub const Using: u32 = 1 << 2;
    pub const AwaitUsing: u32 = (1 << 2) | (1 << 1);
    pub const NestedNamespace: u32 = 1 << 3;
    pub const Synthesized: u32 = 1 << 4;
    pub const Namespace: u32 = 1 << 5;
    pub const OptionalChain: u32 = 1 << 6;
    pub const ExportContext: u32 = 1 << 7;
    pub const ContainsThis: u32 = 1 << 8;
    pub const HasImplicitReturn: u32 = 1 << 9;
    pub const HasExplicitReturn: u32 = 1 << 10;
    pub const GlobalAugmentation: u32 = 1 << 11;
    pub const HasAsyncFunctions: u32 = 1 << 12;
    pub const Ambient: u32 = 1 << 13;
    pub const ThisNodeHasError: u32 = 1 << 14;
    pub const JavaScriptFile: u32 = 1 << 15;
    pub const TypeOnly: u32 = 1 << 16;
    pub const Generator: u32 = 1 << 17;
    pub const QuestionToken: u32 = 1 << 18;
    pub const ExclamationToken: u32 = 1 << 19;
    pub const DotDotDotToken: u32 = 1 << 20;
    pub const ExportEquals: u32 = 1 << 21;
}

/// Token flags emitted by the TypeScript scanner.
pub struct TokenFlags {
    pub const None: u32 = 0;
    pub const PrecedingLineBreak: u32 = 1 << 0;
    pub const PrecedingJSDocComment: u32 = 1 << 1;
    pub const Unterminated: u32 = 1 << 2;
    pub const ExtendedUnicodeEscape: u32 = 1 << 3;
    pub const Scientific: u32 = 1 << 4;
    pub const Octal: u32 = 1 << 5;
    pub const HexSpecifier: u32 = 1 << 6;
    pub const BinarySpecifier: u32 = 1 << 7;
    pub const OctalSpecifier: u32 = 1 << 8;
    pub const ContainsSeparator: u32 = 1 << 9;
    pub const UnicodeEscape: u32 = 1 << 10;
    pub const ContainsInvalidEscape: u32 = 1 << 11;
    pub const SingleQuote: u32 = 1 << 12;
}

/// Script language kind for source files.
pub enum ScriptKind {
    Unknown,
    JS,
    JSX,
    TS,
    TSX,
    External,
    JSON,
    Deferred,
}

/// Target ECMAScript version for emit.
pub enum ScriptTarget {
    ES3,
    ES5,
    ES2015,
    ES2016,
    ES2017,
    ES2018,
    ES2019,
    ES2020,
    ES2021,
    ES2022,
    ES2023,
    ES2024,
    ESNext,
    JSON,
}

/// Module code generation target.
pub enum ModuleKind {
    None,
    CommonJS,
    AMD,
    UMD,
    System,
    ES2015,
    ES2020,
    ES2022,
    ESNext,
    Node16,
    NodeNext,
    Preserve,
}

/// Module resolution strategy.
pub enum ModuleResolutionKind {
    Classic,
    NodeJs,
    Node16,
    NodeNext,
    Bundler,
}

/// Indentation style for code generation and manipulation.
pub enum IndentationText {
    TwoSpaces,
    FourSpaces,
    EightSpaces,
    Tab,

    pub fn asStr(): string {
        return switch (_) {
            .TwoSpaces => "  ",
            .FourSpaces => "    ",
            .EightSpaces => "        ",
            .Tab => "\t",
        };
    }

    pub fn spaceCount(): usize {
        return switch (_) {
            .TwoSpaces => 2,
            .FourSpaces => 4,
            .EightSpaces => 8,
            .Tab => 1,
        };
    }

    pub fn isTab(): bool {
        return _ == .Tab;
    }
}

/// Newline style for code generation and manipulation.
pub enum NewLineKind {
    LineFeed,
    CarriageReturnLineFeed,

    pub fn asStr(): string {
        return switch (_) {
            .LineFeed => "\n",
            .CarriageReturnLineFeed => "\r\n",
        };
    }
}

/// Quote style for string literals.
pub enum QuoteKind {
    Single,
    Double,

    pub fn asStr(): string {
        return switch (_) {
            .Single => "'",
            .Double => "\"",
        };
    }

    pub fn toChar(): u8 {
        return switch (_) {
            .Single => '\'',
            .Double => '"',
        };
    }
}

/// Variable declaration keyword kind.
pub enum VariableDeclarationKind {
    Var,
    Let,
    Const,
    Using,
    AwaitUsing,

    pub fn toKeyword(): string {
        return switch (_) {
            .Var => "var",
            .Let => "let",
            .Const => "const",
            .Using => "using",
            .AwaitUsing => "await using",
        };
    }

    pub static fn fromKeyword(kw: string): VariableDeclarationKind? {
        if (strEq(kw, "var")) return .Var;
        if (strEq(kw, "let")) return .Let;
        if (strEq(kw, "const")) return .Const;
        if (strEq(kw, "using")) return .Using;
        if (strEq(kw, "await using")) return .AwaitUsing;
        return null;
    }
}

/// Member accessibility scope (public / protected / private).
pub enum Scope {
    Public,
    Protected,
    Private,

    pub fn toKeyword(): string {
        return switch (_) {
            .Public => "public",
            .Protected => "protected",
            .Private => "private",
        };
    }

    pub static fn fromSyntaxKind(kind: SyntaxKind): Scope? {
        return switch (kind) {
            .PublicKeyword => .Public,
            .ProtectedKeyword => .Protected,
            .PrivateKeyword => .Private,
            else => null,
        };
    }

    pub static fn fromKeyword(kw: string): Scope? {
        if (strEq(kw, "public")) return .Public;
        if (strEq(kw, "protected")) return .Protected;
        if (strEq(kw, "private")) return .Private;
        return null;
    }
}

/// Module declaration kind (namespace / module / global).
pub enum ModuleDeclarationKind {
    Namespace,
    Module,
    Global,

    pub fn toKeyword(): string {
        return switch (_) {
            .Namespace => "namespace",
            .Module => "module",
            .Global => "global",
        };
    }
}

/// Infer ScriptKind from a file path extension.
pub fn scriptKindFromPath(path: string): ScriptKind {
    if (std.mem.endsWith(u8, path, ".tsx")) return .TSX;
    if (std.mem.endsWith(u8, path, ".ts") or std.mem.endsWith(u8, path, ".mts") or std.mem.endsWith(u8, path, ".cts")) return .TS;
    if (std.mem.endsWith(u8, path, ".jsx")) return .JSX;
    if (std.mem.endsWith(u8, path, ".js") or std.mem.endsWith(u8, path, ".mjs") or std.mem.endsWith(u8, path, ".cjs")) return .JS;
    if (std.mem.endsWith(u8, path, ".json")) return .JSON;
    return .Unknown;
}

/// Return the canonical TypeScript name of a SyntaxKind.
pub fn syntaxKindName(kind: SyntaxKind): string {
    return @tagName(kind);
}

/// Map a keyword string to its SyntaxKind, or null if not a keyword.
pub fn keywordFromText(text: string): SyntaxKind? {
    if (text.len < 2 or text.len > 11) return null;
    const first = text[0];
    if (first == 'a') {
        if (strEq(text, "abstract")) return .AbstractKeyword;
        if (strEq(text, "accessor")) return .AccessorKeyword;
        if (strEq(text, "any")) return .AnyKeyword;
        if (strEq(text, "as")) return .AsKeyword;
        if (strEq(text, "assert")) return .AssertKeyword;
        if (strEq(text, "asserts")) return .AssertsKeyword;
        if (strEq(text, "async")) return .AsyncKeyword;
        if (strEq(text, "await")) return .AwaitKeyword;
        return null;
    }
    if (first == 'b') {
        if (strEq(text, "bigint")) return .BigIntKeyword;
        if (strEq(text, "boolean")) return .BooleanKeyword;
        if (strEq(text, "break")) return .BreakKeyword;
        return null;
    }
    if (first == 'c') {
        if (strEq(text, "case")) return .CaseKeyword;
        if (strEq(text, "catch")) return .CatchKeyword;
        if (strEq(text, "class")) return .ClassKeyword;
        if (strEq(text, "const")) return .ConstKeyword;
        if (strEq(text, "constructor")) return .ConstructorKeyword;
        if (strEq(text, "continue")) return .ContinueKeyword;
        return null;
    }
    if (first == 'd') {
        if (strEq(text, "debugger")) return .DebuggerKeyword;
        if (strEq(text, "declare")) return .DeclareKeyword;
        if (strEq(text, "default")) return .DefaultKeyword;
        if (strEq(text, "defer")) return .DeferKeyword;
        if (strEq(text, "delete")) return .DeleteKeyword;
        if (strEq(text, "do")) return .DoKeyword;
        return null;
    }
    if (first == 'e') {
        if (strEq(text, "else")) return .ElseKeyword;
        if (strEq(text, "enum")) return .EnumKeyword;
        if (strEq(text, "export")) return .ExportKeyword;
        if (strEq(text, "extends")) return .ExtendsKeyword;
        return null;
    }
    if (first == 'f') {
        if (strEq(text, "false")) return .FalseKeyword;
        if (strEq(text, "finally")) return .FinallyKeyword;
        if (strEq(text, "for")) return .ForKeyword;
        if (strEq(text, "from")) return .FromKeyword;
        if (strEq(text, "function")) return .FunctionKeyword;
        return null;
    }
    if (first == 'g') {
        if (strEq(text, "get")) return .GetKeyword;
        if (strEq(text, "global")) return .GlobalKeyword;
        return null;
    }
    if (first == 'i') {
        if (strEq(text, "if")) return .IfKeyword;
        if (strEq(text, "implements")) return .ImplementsKeyword;
        if (strEq(text, "import")) return .ImportKeyword;
        if (strEq(text, "in")) return .InKeyword;
        if (strEq(text, "infer")) return .InferKeyword;
        if (strEq(text, "instanceof")) return .InstanceOfKeyword;
        if (strEq(text, "interface")) return .InterfaceKeyword;
        if (strEq(text, "intrinsic")) return .IntrinsicKeyword;
        if (strEq(text, "is")) return .IsKeyword;
        return null;
    }
    if (first == 'k') {
        if (strEq(text, "keyof")) return .KeyOfKeyword;
        return null;
    }
    if (first == 'l') {
        if (strEq(text, "let")) return .LetKeyword;
        return null;
    }
    if (first == 'm') {
        if (strEq(text, "module")) return .ModuleKeyword;
        return null;
    }
    if (first == 'n') {
        if (strEq(text, "namespace")) return .NamespaceKeyword;
        if (strEq(text, "never")) return .NeverKeyword;
        if (strEq(text, "new")) return .NewKeyword;
        if (strEq(text, "null")) return .NullKeyword;
        if (strEq(text, "number")) return .NumberKeyword;
        return null;
    }
    if (first == 'o') {
        if (strEq(text, "object")) return .ObjectKeyword;
        if (strEq(text, "of")) return .OfKeyword;
        if (strEq(text, "out")) return .OutKeyword;
        if (strEq(text, "override")) return .OverrideKeyword;
        return null;
    }
    if (first == 'p') {
        if (strEq(text, "package")) return .PackageKeyword;
        if (strEq(text, "private")) return .PrivateKeyword;
        if (strEq(text, "protected")) return .ProtectedKeyword;
        if (strEq(text, "public")) return .PublicKeyword;
        return null;
    }
    if (first == 'r') {
        if (strEq(text, "readonly")) return .ReadonlyKeyword;
        if (strEq(text, "require")) return .RequireKeyword;
        if (strEq(text, "return")) return .ReturnKeyword;
        return null;
    }
    if (first == 's') {
        if (strEq(text, "satisfies")) return .SatisfiesKeyword;
        if (strEq(text, "set")) return .SetKeyword;
        if (strEq(text, "static")) return .StaticKeyword;
        if (strEq(text, "string")) return .StringKeyword;
        if (strEq(text, "super")) return .SuperKeyword;
        if (strEq(text, "switch")) return .SwitchKeyword;
        if (strEq(text, "symbol")) return .SymbolKeyword;
        return null;
    }
    if (first == 't') {
        if (strEq(text, "this")) return .ThisKeyword;
        if (strEq(text, "throw")) return .ThrowKeyword;
        if (strEq(text, "true")) return .TrueKeyword;
        if (strEq(text, "try")) return .TryKeyword;
        if (strEq(text, "type")) return .TypeKeyword;
        if (strEq(text, "typeof")) return .TypeOfKeyword;
        return null;
    }
    if (first == 'u') {
        if (strEq(text, "undefined")) return .UndefinedKeyword;
        if (strEq(text, "unique")) return .UniqueKeyword;
        if (strEq(text, "unknown")) return .UnknownKeyword;
        if (strEq(text, "using")) return .UsingKeyword;
        return null;
    }
    if (first == 'v') {
        if (strEq(text, "var")) return .VarKeyword;
        if (strEq(text, "void")) return .VoidKeyword;
        return null;
    }
    if (first == 'w') {
        if (strEq(text, "while")) return .WhileKeyword;
        if (strEq(text, "with")) return .WithKeyword;
        return null;
    }
    if (first == 'y') {
        if (strEq(text, "yield")) return .YieldKeyword;
        return null;
    }
    return null;
}

/// Return the canonical source text for a punctuation or keyword token.
pub fn textFromSyntaxKind(kind: SyntaxKind): string {
    return switch (kind) {
        .OpenBraceToken => "{",
        .CloseBraceToken => "}",
        .OpenParenToken => "(",
        .CloseParenToken => ")",
        .OpenBracketToken => "[",
        .CloseBracketToken => "]",
        .DotToken => ".",
        .DotDotDotToken => "...",
        .SemicolonToken => ";",
        .CommaToken => ",",
        .QuestionDotToken => "?.",
        .LessThanToken => "<",
        .LessThanSlashToken => "</",
        .GreaterThanToken => ">",
        .LessThanEqualsToken => "<=",
        .GreaterThanEqualsToken => ">=",
        .EqualsEqualsToken => "==",
        .ExclamationEqualsToken => "!=",
        .EqualsEqualsEqualsToken => "===",
        .ExclamationEqualsEqualsToken => "!==",
        .EqualsGreaterThanToken => "=>",
        .PlusToken => "+",
        .MinusToken => "-",
        .AsteriskToken => "*",
        .AsteriskAsteriskToken => "**",
        .SlashToken => "/",
        .PercentToken => "%",
        .PlusPlusToken => "++",
        .MinusMinusToken => "--",
        .LessThanLessThanToken => "<<",
        .GreaterThanGreaterThanToken => ">>",
        .GreaterThanGreaterThanGreaterThanToken => ">>>",
        .AmpersandToken => "&",
        .BarToken => "|",
        .CaretToken => "^",
        .ExclamationToken => "!",
        .TildeToken => "~",
        .AmpersandAmpersandToken => "&&",
        .BarBarToken => "||",
        .QuestionToken => "?",
        .ColonToken => ":",
        .AtToken => "@",
        .QuestionQuestionToken => "??",
        .BacktickToken => "`",
        .HashToken => "#",
        .EqualsToken => "=",
        .PlusEqualsToken => "+=",
        .MinusEqualsToken => "-=",
        .AsteriskEqualsToken => "*=",
        .AsteriskAsteriskEqualsToken => "**=",
        .SlashEqualsToken => "/=",
        .PercentEqualsToken => "%=",
        .LessThanLessThanEqualsToken => "<<=",
        .GreaterThanGreaterThanEqualsToken => ">>=",
        .GreaterThanGreaterThanGreaterThanEqualsToken => ">>>=",
        .AmpersandEqualsToken => "&=",
        .BarEqualsToken => "|=",
        .BarBarEqualsToken => "||=",
        .AmpersandAmpersandEqualsToken => "&&=",
        .QuestionQuestionEqualsToken => "??=",
        .CaretEqualsToken => "^=",
        .BreakKeyword => "break",
        .CaseKeyword => "case",
        .CatchKeyword => "catch",
        .ClassKeyword => "class",
        .ConstKeyword => "const",
        .ContinueKeyword => "continue",
        .DebuggerKeyword => "debugger",
        .DefaultKeyword => "default",
        .DeleteKeyword => "delete",
        .DoKeyword => "do",
        .ElseKeyword => "else",
        .EnumKeyword => "enum",
        .ExportKeyword => "export",
        .ExtendsKeyword => "extends",
        .FalseKeyword => "false",
        .FinallyKeyword => "finally",
        .ForKeyword => "for",
        .FunctionKeyword => "function",
        .IfKeyword => "if",
        .ImportKeyword => "import",
        .InKeyword => "in",
        .InstanceOfKeyword => "instanceof",
        .NewKeyword => "new",
        .NullKeyword => "null",
        .ReturnKeyword => "return",
        .SuperKeyword => "super",
        .SwitchKeyword => "switch",
        .ThisKeyword => "this",
        .ThrowKeyword => "throw",
        .TrueKeyword => "true",
        .TryKeyword => "try",
        .TypeOfKeyword => "typeof",
        .VarKeyword => "var",
        .VoidKeyword => "void",
        .WhileKeyword => "while",
        .WithKeyword => "with",
        .ImplementsKeyword => "implements",
        .InterfaceKeyword => "interface",
        .LetKeyword => "let",
        .PackageKeyword => "package",
        .PrivateKeyword => "private",
        .ProtectedKeyword => "protected",
        .PublicKeyword => "public",
        .StaticKeyword => "static",
        .YieldKeyword => "yield",
        .AbstractKeyword => "abstract",
        .AccessorKeyword => "accessor",
        .AsKeyword => "as",
        .AssertsKeyword => "asserts",
        .AssertKeyword => "assert",
        .AnyKeyword => "any",
        .AsyncKeyword => "async",
        .AwaitKeyword => "await",
        .BooleanKeyword => "boolean",
        .ConstructorKeyword => "constructor",
        .DeclareKeyword => "declare",
        .GetKeyword => "get",
        .InferKeyword => "infer",
        .IntrinsicKeyword => "intrinsic",
        .IsKeyword => "is",
        .KeyOfKeyword => "keyof",
        .ModuleKeyword => "module",
        .NamespaceKeyword => "namespace",
        .NeverKeyword => "never",
        .OutKeyword => "out",
        .ReadonlyKeyword => "readonly",
        .RequireKeyword => "require",
        .NumberKeyword => "number",
        .ObjectKeyword => "object",
        .SatisfiesKeyword => "satisfies",
        .SetKeyword => "set",
        .StringKeyword => "string",
        .SymbolKeyword => "symbol",
        .TypeKeyword => "type",
        .UndefinedKeyword => "undefined",
        .UniqueKeyword => "unique",
        .UnknownKeyword => "unknown",
        .UsingKeyword => "using",
        .FromKeyword => "from",
        .GlobalKeyword => "global",
        .BigIntKeyword => "bigint",
        .OverrideKeyword => "override",
        .OfKeyword => "of",
        .DeferKeyword => "defer",
        else => "",
    };
}

/// True if `kind` is a trivia token (comments, whitespace, newlines, shebang).
pub fn isTriviaKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.SingleLineCommentTrivia) and v <= @intFromEnum(SyntaxKind.NonTextFileMarkerTrivia);
}

/// True if `kind` is a literal token.
pub fn isLiteralKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return (v >= @intFromEnum(SyntaxKind.NumericLiteral) and v <= @intFromEnum(SyntaxKind.NoSubstitutionTemplateLiteral)) or
        kind == .TrueKeyword or kind == .FalseKeyword or kind == .NullKeyword;
}

/// True if `kind` is a punctuation or operator token.
pub fn isPunctuationKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.OpenBraceToken) and v <= @intFromEnum(SyntaxKind.CaretEqualsToken);
}

/// True if `kind` is any keyword (reserved, strict-mode reserved, or contextual).
pub fn isKeywordKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.BreakKeyword) and v <= @intFromEnum(SyntaxKind.DeferKeyword);
}

/// True if `kind` is a strict ECMAScript reserved word.
pub fn isReservedWord(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.BreakKeyword) and v <= @intFromEnum(SyntaxKind.WithKeyword);
}

/// True if `kind` is a contextual keyword (can be used as an identifier in most positions).
pub fn isContextualKeyword(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.AbstractKeyword) and v <= @intFromEnum(SyntaxKind.DeferKeyword);
}

/// True if `kind` can be used as an identifier or property name.
pub fn isIdentifierOrKeyword(kind: SyntaxKind): bool {
    return kind == .Identifier or kind == .PrivateIdentifier or isKeywordKind(kind);
}

/// True if `kind` is a token (not a composite AST node).
pub fn isTokenKind(kind: SyntaxKind): bool {
    return @intFromEnum(kind) <= @intFromEnum(SyntaxKind.DeferKeyword);
}

/// True if `kind` is a valid declaration/member modifier keyword.
pub fn isModifierKind(kind: SyntaxKind): bool {
    return switch (kind) {
        .AbstractKeyword,
        .AccessorKeyword,
        .AsyncKeyword,
        .ConstKeyword,
        .DeclareKeyword,
        .DefaultKeyword,
        .ExportKeyword,
        .InKeyword,
        .PrivateKeyword,
        .ProtectedKeyword,
        .PublicKeyword,
        .ReadonlyKeyword,
        .OutKeyword,
        .OverrideKeyword,
        .StaticKeyword,
        => true,
        else => false,
    };
}

/// Map a modifier SyntaxKind to its ModifierFlags bit.
pub fn modifierFlagFromKind(kind: SyntaxKind): u32 {
    return switch (kind) {
        .PublicKeyword => ModifierFlags.Public,
        .PrivateKeyword => ModifierFlags.Private,
        .ProtectedKeyword => ModifierFlags.Protected,
        .ReadonlyKeyword => ModifierFlags.Readonly,
        .OverrideKeyword => ModifierFlags.Override,
        .ExportKeyword => ModifierFlags.Export,
        .AbstractKeyword => ModifierFlags.Abstract,
        .DeclareKeyword => ModifierFlags.Ambient,
        .StaticKeyword => ModifierFlags.Static,
        .AccessorKeyword => ModifierFlags.Accessor,
        .AsyncKeyword => ModifierFlags.Async,
        .DefaultKeyword => ModifierFlags.Default,
        .ConstKeyword => ModifierFlags.Const,
        .InKeyword => ModifierFlags.In,
        .OutKeyword => ModifierFlags.Out,
        .Decorator => ModifierFlags.Decorator,
        else => ModifierFlags.None,
    };
}

/// True if `kind` is an assignment operator token (`=`, `+=`, `??=`, etc.).
pub fn isAssignmentOperator(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.EqualsToken) and v <= @intFromEnum(SyntaxKind.CaretEqualsToken);
}

/// Return binary operator precedence (higher binds tighter), or 0 if not a binary operator.
pub fn getBinaryOperatorPrecedence(kind: SyntaxKind): u8 {
    return switch (kind) {
        .EqualsToken,
        .PlusEqualsToken,
        .MinusEqualsToken,
        .AsteriskEqualsToken,
        .AsteriskAsteriskEqualsToken,
        .SlashEqualsToken,
        .PercentEqualsToken,
        .LessThanLessThanEqualsToken,
        .GreaterThanGreaterThanEqualsToken,
        .GreaterThanGreaterThanGreaterThanEqualsToken,
        .AmpersandEqualsToken,
        .BarEqualsToken,
        .BarBarEqualsToken,
        .AmpersandAmpersandEqualsToken,
        .QuestionQuestionEqualsToken,
        .CaretEqualsToken,
        => 2,
        .QuestionQuestionToken => 4,
        .BarBarToken => 5,
        .AmpersandAmpersandToken => 6,
        .BarToken => 7,
        .CaretToken => 8,
        .AmpersandToken => 9,
        .EqualsEqualsToken,
        .ExclamationEqualsToken,
        .EqualsEqualsEqualsToken,
        .ExclamationEqualsEqualsToken,
        => 10,
        .LessThanToken,
        .GreaterThanToken,
        .LessThanEqualsToken,
        .GreaterThanEqualsToken,
        .InstanceOfKeyword,
        .InKeyword,
        => 11,
        .LessThanLessThanToken,
        .GreaterThanGreaterThanToken,
        .GreaterThanGreaterThanGreaterThanToken,
        => 12,
        .PlusToken, .MinusToken => 13,
        .AsteriskToken, .SlashToken, .PercentToken => 14,
        .AsteriskAsteriskToken => 15,
        else => 0,
    };
}

/// True if `kind` is a binary operator.
pub fn isBinaryOperator(kind: SyntaxKind): bool {
    return getBinaryOperatorPrecedence(kind) > 0;
}

/// True if `kind` is right-associative (`=`, `+=`, `**`).
pub fn isRightAssociativeOperator(kind: SyntaxKind): bool {
    return isAssignmentOperator(kind) or kind == .AsteriskAsteriskToken;
}

/// True if `kind` is a prefix unary operator (`+`, `-`, `!`, `~`, `++`, `--`).
pub fn isPrefixUnaryOperator(kind: SyntaxKind): bool {
    return switch (kind) {
        .PlusToken, .MinusToken, .ExclamationToken, .TildeToken, .PlusPlusToken, .MinusMinusToken => true,
        else => false,
    };
}

/// True if `kind` is a postfix unary operator (`++`, `--`).
pub fn isPostfixUnaryOperator(kind: SyntaxKind): bool {
    return kind == .PlusPlusToken or kind == .MinusMinusToken;
}

/// True if `kind` is a keyword type (`string`, `number`, `boolean`, `any`, `void`, `never`, `unknown`, `object`, `symbol`, `bigint`, `undefined`, `null`).
pub fn isKeywordTypeKind(kind: SyntaxKind): bool {
    return switch (kind) {
        .AnyKeyword,
        .UnknownKeyword,
        .NumberKeyword,
        .BigIntKeyword,
        .ObjectKeyword,
        .BooleanKeyword,
        .StringKeyword,
        .SymbolKeyword,
        .VoidKeyword,
        .UndefinedKeyword,
        .NullKeyword,
        .NeverKeyword,
        .IntrinsicKeyword,
        => true,
        else => false,
    };
}

/// True if `kind` is an AST declaration node.
pub fn isDeclarationKind(kind: SyntaxKind): bool {
    return switch (kind) {
        .FunctionDeclaration,
        .ClassDeclaration,
        .InterfaceDeclaration,
        .TypeAliasDeclaration,
        .EnumDeclaration,
        .EnumMember,
        .ModuleDeclaration,
        .VariableDeclaration,
        .Parameter,
        .TypeParameter,
        .PropertyDeclaration,
        .PropertySignature,
        .MethodDeclaration,
        .MethodSignature,
        .Constructor,
        .GetAccessor,
        .SetAccessor,
        .CallSignature,
        .ConstructSignature,
        .IndexSignature,
        .ImportDeclaration,
        .ImportClause,
        .NamespaceImport,
        .ImportSpecifier,
        .ImportEqualsDeclaration,
        .ExportDeclaration,
        .ExportSpecifier,
        .ExportAssignment,
        .NamespaceExport,
        .NamespaceExportDeclaration,
        .ClassStaticBlockDeclaration,
        => true,
        else => false,
    };
}

/// True if `kind` is a statement node.
pub fn isStatementKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return (v >= @intFromEnum(SyntaxKind.Block) and v <= @intFromEnum(SyntaxKind.DebuggerStatement)) or
        kind == .FunctionDeclaration or
        kind == .ClassDeclaration or
        kind == .InterfaceDeclaration or
        kind == .TypeAliasDeclaration or
        kind == .EnumDeclaration or
        kind == .ModuleDeclaration or
        kind == .ImportDeclaration or
        kind == .ImportEqualsDeclaration or
        kind == .ExportDeclaration or
        kind == .ExportAssignment or
        kind == .NamespaceExportDeclaration;
}

/// True if `kind` is an expression node.
pub fn isExpressionKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return (v >= @intFromEnum(SyntaxKind.ArrayLiteralExpression) and v <= @intFromEnum(SyntaxKind.SatisfiesExpression)) or
        kind == .Identifier or
        kind == .PrivateIdentifier or
        kind == .ThisKeyword or
        kind == .SuperKeyword or
        isLiteralKind(kind);
}

/// True if `kind` is a type node.
pub fn isTypeNodeKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return (v >= @intFromEnum(SyntaxKind.TypePredicate) and v <= @intFromEnum(SyntaxKind.ImportType)) or
        isKeywordTypeKind(kind);
}

/// True if `kind` is a JSX node.
pub fn isJsxKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.JsxElement) and v <= @intFromEnum(SyntaxKind.JsxNamespacedName);
}

/// True if `kind` is a JSDoc node or tag.
pub fn isJsDocKind(kind: SyntaxKind): bool {
    const v = @intFromEnum(kind);
    return v >= @intFromEnum(SyntaxKind.JSDocTypeExpression) and v <= @intFromEnum(SyntaxKind.JSDocImportTag);
}

/// True if `kind` is a class member node.
pub fn isClassElementKind(kind: SyntaxKind): bool {
    return switch (kind) {
        .PropertyDeclaration,
        .MethodDeclaration,
        .Constructor,
        .GetAccessor,
        .SetAccessor,
        .IndexSignature,
        .ClassStaticBlockDeclaration,
        .SemicolonClassElement,
        => true,
        else => false,
    };
}

/// True if `kind` is a type/interface member node.
pub fn isTypeElementKind(kind: SyntaxKind): bool {
    return switch (kind) {
        .PropertySignature,
        .MethodSignature,
        .CallSignature,
        .ConstructSignature,
        .IndexSignature,
        .GetAccessor,
        .SetAccessor,
        => true,
        else => false,
    };
}
