// Type definitions for CP

export enum SyntaxKind {
    Unknown = 0,
    EndOfFileToken = 1,
    SingleLineCommentTrivia = 2,
    MultiLineCommentTrivia = 3,
    NewLineTrivia = 4,
    WhitespaceTrivia = 5,
    ShebangTrivia = 6,
    ConflictMarkerTrivia = 7,
    NonTextFileMarkerTrivia = 8,
    NumericLiteral = 9,
    BigIntLiteral = 10,
    StringLiteral = 11,
    JsxText = 12,
    JsxTextAllWhiteSpaces = 13,
    RegularExpressionLiteral = 14,
    NoSubstitutionTemplateLiteral = 15,
    TemplateHead = 16,
    TemplateMiddle = 17,
    TemplateTail = 18,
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
    Identifier = 80,
    PrivateIdentifier = 81,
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
    ImplementsKeyword = 119,
    InterfaceKeyword = 120,
    LetKeyword = 121,
    PackageKeyword = 122,
    PrivateKeyword = 123,
    ProtectedKeyword = 124,
    PublicKeyword = 125,
    StaticKeyword = 126,
    YieldKeyword = 127,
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
    QualifiedName = 167,
    ComputedPropertyName = 168,
    TypeParameter = 169,
    Parameter = 170,
    Decorator = 171,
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
    ObjectBindingPattern = 207,
    ArrayBindingPattern = 208,
    BindingElement = 209,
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
    TemplateSpan = 240,
    SemicolonClassElement = 241,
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
    ExternalModuleReference = 284,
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
    CaseClause = 297,
    DefaultClause = 298,
    HeritageClause = 299,
    CatchClause = 300,
    ImportAttributes = 301,
    ImportAttribute = 302,
    PropertyAssignment = 303,
    ShorthandPropertyAssignment = 304,
    SpreadAssignment = 305,
    EnumMember = 306,
    SourceFile = 308,
    Bundle = 309,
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
    SyntaxList = 355,
    NotEmittedStatement = 356
}

export class ModifierFlags {
}

export class NodeFlags {
}

export class TokenFlags {
}

export enum ScriptKind {
    Unknown,
    JS,
    JSX,
    TS,
    TSX,
    External,
    JSON,
    Deferred
}

export enum ScriptTarget {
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
    JSON
}

export enum ModuleKind {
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
    Preserve
}

export enum ModuleResolutionKind {
    Classic,
    NodeJs,
    Node16,
    NodeNext,
    Bundler
}

export enum IndentationText {
    TwoSpaces,
    FourSpaces,
    EightSpaces,
    Tab
}

export enum NewLineKind {
    LineFeed,
    CarriageReturnLineFeed
}

export enum QuoteKind {
    Single,
    Double
}

export enum VariableDeclarationKind {
    Var,
    Let,
    Const,
    Using,
    AwaitUsing
}

export enum Scope {
    Public,
    Protected,
    Private
}

export enum ModuleDeclarationKind {
    Namespace,
    Module,
    Global
}

export fn scriptKindFromPath(path: string): ScriptKind;
export fn syntaxKindName(kind: SyntaxKind): string;
export fn keywordFromText(text: string): SyntaxKind?;
export fn textFromSyntaxKind(kind: SyntaxKind): string;
export fn isTriviaKind(kind: SyntaxKind): bool;
export fn isLiteralKind(kind: SyntaxKind): bool;
export fn isPunctuationKind(kind: SyntaxKind): bool;
export fn isKeywordKind(kind: SyntaxKind): bool;
export fn isReservedWord(kind: SyntaxKind): bool;
export fn isContextualKeyword(kind: SyntaxKind): bool;
export fn isIdentifierOrKeyword(kind: SyntaxKind): bool;
export fn isTokenKind(kind: SyntaxKind): bool;
export fn isModifierKind(kind: SyntaxKind): bool;
export fn modifierFlagFromKind(kind: SyntaxKind): u32;
export fn isAssignmentOperator(kind: SyntaxKind): bool;
export fn getBinaryOperatorPrecedence(kind: SyntaxKind): u8;
export fn isBinaryOperator(kind: SyntaxKind): bool;
export fn isRightAssociativeOperator(kind: SyntaxKind): bool;
export fn isPrefixUnaryOperator(kind: SyntaxKind): bool;
export fn isPostfixUnaryOperator(kind: SyntaxKind): bool;
export fn isKeywordTypeKind(kind: SyntaxKind): bool;
export fn isDeclarationKind(kind: SyntaxKind): bool;
export fn isStatementKind(kind: SyntaxKind): bool;
export fn isExpressionKind(kind: SyntaxKind): bool;
export fn isTypeNodeKind(kind: SyntaxKind): bool;
export fn isJsxKind(kind: SyntaxKind): bool;
export fn isJsDocKind(kind: SyntaxKind): bool;
export fn isClassElementKind(kind: SyntaxKind): bool;
export fn isTypeElementKind(kind: SyntaxKind): bool;
export error TsMorphErr { ArgumentError, ArgumentNullOrWhitespaceError, ArgumentOutOfRangeError, ArgumentTypeError, DirectoryNotFoundError, FileNotFoundError, InvalidOperationError, NotImplementedError, NotSupportedError, PathNotFoundError, ManipulationError, ParseError, OutOfMemory }

export enum TsMorphErrorKind {
    ArgumentError,
    ArgumentNullOrWhitespaceError,
    ArgumentOutOfRangeError,
    ArgumentTypeError,
    DirectoryNotFoundError,
    FileNotFoundError,
    InvalidOperationError,
    NotImplementedError,
    NotSupportedError,
    PathNotFoundError,
    ManipulationError,
    ParseError
}

export class TsMorphError {
    kind: TsMorphErrorKind,
    arg_name: string,
    message: string,
    file_path: string,
    old_text: string,
    new_text: string,
    line: u32,
    column: u32,
    owned_message: bool,
    fn argumentError(arg_name: string, message: string): TsMorphError;
    fn argumentNullOrWhitespace(arg_name: string): TsMorphError;
    fn argumentOutOfRange(arg_name: string, message: string): TsMorphError;
    fn argumentTypeError(arg_name: string, expected_type: string): TsMorphError;
    fn directoryNotFound(dir_path: string): TsMorphError;
    fn fileNotFound(file_path: string): TsMorphError;
    fn pathNotFound(path: string): TsMorphError;
    fn invalidOperation(message: string): TsMorphError;
    fn notImplemented(message: string): TsMorphError;
    fn notSupported(message: string): TsMorphError;
    fn manipulationError(file_path: string, old_text: string, new_text: string, message: string): TsMorphError;
    fn parseError(file_path: string, line: u32, column: u32, message: string): TsMorphError;
    fn format(alloc: std.mem.Allocator): !string;
    fn isFileSystemError(): bool;
    fn isArgumentError(): bool;
}

export class ErrorBag {
    items: std.ArrayListUnmanaged(TsMorphError),
    owned_strings: std.ArrayListUnmanaged([]u8),
    fn init(): ErrorBag;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, err_val: TsMorphError): !void;
    fn pushFormatted(_: auto, alloc: std.mem.Allocator, kind: TsMorphErrorKind, file_path: string, line: u32, col: u32, msg: string): !void;
    fn count(): usize;
    fn isEmpty(): bool;
    fn hasErrors(): bool;
    fn get(index: usize): TsMorphError?;
    fn last(): TsMorphError?;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn formatAll(alloc: std.mem.Allocator): !string;
}

export class DiagnosticMessageChain {
    message_text: string,
    category: u8,
    code: u32,
    next: &[]DiagnosticMessageChain,
    fn flatten(alloc: std.mem.Allocator, new_line: string): !string;
}

export fn isBlankOrWhitespace(s: string): bool;
export fn assertNotBlank(s: string): void ! TsMorphErr;
export fn assertIndexInRange(idx: usize, max_inclusive: usize): void ! TsMorphErr;
export fn assertIndexStrict(idx: usize, len: usize): void ! TsMorphErr;
export fn isValidTsIdentifier(name: string): bool;
export fn assertValidIdentifier(name: string): void ! TsMorphErr;
export fn formatNotFoundMessage(alloc: std.mem.Allocator, entity_kind: string, name: string): !string;
export fn errorKindEquals(a: TsMorphErrorKind, b: TsMorphErrorKind): bool;
export fn isValidFilePath(path: string): bool;
export fn assertValidFilePath(path: string): void ! TsMorphErr;
export class CodeBlockWriterOptions {
    new_line: string,
    indent_number_of_spaces: usize,
    use_tabs: bool,
    use_single_quote: bool,
    fn fromSettings(indent: IndentationText, nl: NewLineKind, quote: QuoteKind): CodeBlockWriterOptions;
}

export enum CommentChar {
    None,
    Line,
    Star
}

export class CodeBlockWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    new_line: string,
    indent_number_of_spaces: usize,
    use_tabs: bool,
    use_single_quote: bool,
    current_indentation: usize,
    queued_indentation: usize?,
    queued_only_if_not_block: bool,
    is_on_first_line_of_block: bool,
    comment_char: CommentChar,
    string_char: u8?,
    is_escaped: bool,
    template_brace_depth: usize,
    fn init(alloc: std.mem.Allocator, opts: CodeBlockWriterOptions): CodeBlockWriter;
    fn initDefault(alloc: std.mem.Allocator): CodeBlockWriter;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn getOptions(): CodeBlockWriterOptions;
    fn getIndentationLevel(): usize;
    fn setIndentationLevel(_: auto, level: usize);
    fn queueIndentationLevel(_: auto, level: usize);
    fn getLength(): usize;
    fn getText(): string;
    fn toString(): string;
    fn toOwnedSlice(_: auto): ![]u8;
    fn isInComment(): bool;
    fn isInString(): bool;
    fn isAtStartOfFirstLineOfBlock(): bool;
    fn isLastNewLine(): bool;
    fn isLastBlankLine(): bool;
    fn isLastSpace(): bool;
    fn isLastTab(): bool;
    fn getLastChar(): u8?;
    fn endsWith(suffix: string): bool;
    fn getQuoteChar(): u8;
    fn getQuoteString(): string;
    fn writeIndent(_: auto, times: usize): !void;
    fn writeIndentIfAtLineStart(_: auto): !void;
    fn updateStateForChar(_: auto, ch: u8, prev: u8);
    fn write(_: auto, text: string): !void;
    fn writeLine(_: auto, text: string): !void;
    fn newLine(_: auto): !void;
    fn newLineIfLastNot(_: auto): !void;
    fn blankLine(_: auto): !void;
    fn blankLineIfLastNot(_: auto): !void;
    fn space(_: auto, times: usize): !void;
    fn spaceIfLastNot(_: auto): !void;
    fn tab(_: auto, times: usize): !void;
    fn tabIfLastNot(_: auto): !void;
    fn quoteChar(_: auto): !void;
    fn quote(_: auto, text: string): !void;
    fn conditionalWrite(_: auto, condition: bool, text: string): !void;
    fn conditionalWriteLine(_: auto, condition: bool, text: string): !void;
    fn conditionalNewLine(_: auto, condition: bool): !void;
    fn conditionalBlankLine(_: auto, condition: bool): !void;
    fn conditionalSpace(_: auto, condition: bool): !void;
    fn openBlock(_: auto): !void;
    fn closeBlock(_: auto): !void;
    fn closeBlockWith(_: auto, suffix: string): !void;
    fn openInlineBlock(_: auto): !void;
    fn indentPush(_: auto);
    fn indentPop(_: auto);
    fn writeBlockBody(_: auto, body: string): !void;
    fn writeSeparated(_: auto, items: &[]string, separator: string): !void;
    fn writeJsDoc(_: auto, description: string, tags: &[]JsDocTagEntry): !void;
    fn writeInt(_: auto, val: i64): !void;
    fn writeUint(_: auto, val: u64): !void;
    fn trimEndWhitespace(_: auto);
}

export class JsDocTagEntry {
    tag_name: string,
    text: string,
}

export fn escapeStringLiteral(alloc: std.mem.Allocator, text: string, quote: QuoteKind): !string;
export fn unescapeStringLiteral(alloc: std.mem.Allocator, raw: string): !string;
export class RuntimeDirEntry {
    name: string,
    is_file: bool,
    is_directory: bool,
    is_symlink: bool,
}

export fn standardizePath(alloc: std.mem.Allocator, raw_path: string): ![]u8;
export fn resolvePath(alloc: std.mem.Allocator, base_dir: string, target: string): !string;
export fn joinPaths(alloc: std.mem.Allocator, a: string, b: string): ![]u8;
export fn getDirName(path: string): string;
export fn getBaseName(path: string): string;
export fn getExtension(path: string): string;
export fn getBaseNameWithoutExtension(path: string): string;
export fn isAbsolutePath(path: string): bool;
export fn isPathAncestor(ancestor: string, descendant: string): bool;
export fn getRelativePath(alloc: std.mem.Allocator, from_dir: string, to_path: string): !string;
export fn getRelativePathAsModuleSpecifier(alloc: std.mem.Allocator, from_file: string, to_file: string): !string;
export fn matchGlob(pattern: string, path: string): bool;
export class VirtualFile {
    path: []u8,
    content: []u8,
}

export class InMemoryFileSystemHost {
    alloc: std.mem.Allocator,
    cwd: []u8,
    files: std.ArrayListUnmanaged(VirtualFile),
    directories: std.ArrayListUnmanaged([]u8),
    case_sensitive: bool,
    fn init(alloc: std.mem.Allocator): !InMemoryFileSystemHost;
    fn deinit(_: auto);
    fn isCaseSensitive(): bool;
    fn getCurrentDirectory(): string;
    fn setCurrentDirectory(_: auto, dir_path: string): !void;
    fn pathEq(a: string, b: string): bool;
    fn findFileIndex(norm_path: string): usize?;
    fn findDirIndex(norm_path: string): usize?;
    fn ensureDirInternal(_: auto, norm_dir: string): !void;
    fn mkdirSync(_: auto, dir_path: string): !void;
    fn writeFileSync(_: auto, file_path: string, content: string): !void;
    fn readFileSync(file_path: string): string ! TsMorphErr;
    fn fileExistsSync(file_path: string): bool;
    fn directoryExistsSync(dir_path: string): bool;
    fn deleteSync(_: auto, target_path: string): !void;
    fn copySync(_: auto, src_path: string, dest_path: string): !void;
    fn moveSync(_: auto, src_path: string, dest_path: string): !void;
    fn readDirSync(alloc: std.mem.Allocator, dir_path: string): ![]RuntimeDirEntry;
    fn globSync(alloc: std.mem.Allocator, patterns: &[]string): ![]string;
    fn getFileCount(): usize;
    fn getDirectoryCount(): usize;
    fn getAllFilePaths(alloc: std.mem.Allocator): ![]string;
    fn getAllDirectoryPaths(alloc: std.mem.Allocator): ![]string;
}

export enum StructureKind {
    CallSignature,
    Class,
    ClassStaticBlock,
    Constructor,
    ConstructorOverload,
    ConstructSignature,
    Decorator,
    Enum,
    EnumMember,
    ExportAssignment,
    ExportDeclaration,
    ExportSpecifier,
    Function,
    FunctionOverload,
    GetAccessor,
    ImportAttribute,
    ImportDeclaration,
    ImportSpecifier,
    IndexSignature,
    Interface,
    JSDoc,
    JSDocTag,
    JsxAttribute,
    JsxSpreadAttribute,
    Method,
    MethodOverload,
    MethodSignature,
    Module,
    Parameter,
    Property,
    PropertyAssignment,
    PropertySignature,
    SetAccessor,
    ShorthandPropertyAssignment,
    SourceFile,
    SpreadAssignment,
    TypeAlias,
    TypeParameter,
    VariableDeclaration,
    VariableStatement
}

export class JSDocTagStructure {
    kind: StructureKind,
    tag_name: string,
    text: string,
}

export class JSDocStructure {
    kind: StructureKind,
    description: string,
    tags: &[]JSDocTagStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class DecoratorStructure {
    kind: StructureKind,
    name: string,
    arguments: &[]string,
    is_decorator_factory: bool,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class TypeParameterDeclarationStructure {
    kind: StructureKind,
    name: string,
    constraint: string,
    default_type: string,
    is_const: bool,
    variance_in: bool,
    variance_out: bool,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ParameterDeclarationStructure {
    kind: StructureKind,
    name: string,
    type_text: string,
    initializer: string,
    has_question_token: bool,
    is_rest_parameter: bool,
    is_readonly: bool,
    is_override: bool,
    scope: Scope?,
    decorators: &[]DecoratorStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ImportSpecifierStructure {
    kind: StructureKind,
    name: string,
    alias: string,
    is_type_only: bool,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ImportDeclarationStructure {
    kind: StructureKind,
    is_type_only: bool,
    default_import: string,
    namespace_import: string,
    named_imports: &[]ImportSpecifierStructure,
    module_specifier: string,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ExportSpecifierStructure {
    kind: StructureKind,
    name: string,
    alias: string,
    is_type_only: bool,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ExportDeclarationStructure {
    kind: StructureKind,
    is_type_only: bool,
    namespace_export: string,
    named_exports: &[]ExportSpecifierStructure,
    module_specifier: string,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ExportAssignmentStructure {
    kind: StructureKind,
    is_export_equals: bool,
    expression: string,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class PropertyDeclarationStructure {
    kind: StructureKind,
    name: string,
    type_text: string,
    initializer: string,
    has_question_token: bool,
    has_exclamation_token: bool,
    is_static: bool,
    is_readonly: bool,
    is_abstract: bool,
    is_override: bool,
    has_declare_keyword: bool,
    scope: Scope?,
    decorators: &[]DecoratorStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class PropertySignatureStructure {
    kind: StructureKind,
    name: string,
    type_text: string,
    has_question_token: bool,
    is_readonly: bool,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class MethodSignatureStructure {
    kind: StructureKind,
    name: string,
    has_question_token: bool,
    type_parameters: &[]TypeParameterDeclarationStructure,
    parameters: &[]ParameterDeclarationStructure,
    return_type: string,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class MethodDeclarationStructure {
    kind: StructureKind,
    name: string,
    has_question_token: bool,
    is_static: bool,
    is_async: bool,
    is_generator: bool,
    is_abstract: bool,
    is_override: bool,
    scope: Scope?,
    type_parameters: &[]TypeParameterDeclarationStructure,
    parameters: &[]ParameterDeclarationStructure,
    return_type: string,
    statements: string,
    decorators: &[]DecoratorStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ConstructorDeclarationStructure {
    kind: StructureKind,
    scope: Scope?,
    parameters: &[]ParameterDeclarationStructure,
    statements: string,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class GetAccessorDeclarationStructure {
    kind: StructureKind,
    name: string,
    is_static: bool,
    is_abstract: bool,
    scope: Scope?,
    return_type: string,
    statements: string,
    decorators: &[]DecoratorStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class SetAccessorDeclarationStructure {
    kind: StructureKind,
    name: string,
    is_static: bool,
    is_abstract: bool,
    scope: Scope?,
    parameters: &[]ParameterDeclarationStructure,
    statements: string,
    decorators: &[]DecoratorStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class FunctionDeclarationStructure {
    kind: StructureKind,
    name: string,
    is_exported: bool,
    is_default_export: bool,
    has_declare_keyword: bool,
    is_async: bool,
    is_generator: bool,
    is_overload: bool,
    type_parameters: &[]TypeParameterDeclarationStructure,
    parameters: &[]ParameterDeclarationStructure,
    return_type: string,
    statements: string,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ClassDeclarationStructure {
    kind: StructureKind,
    name: string,
    is_exported: bool,
    is_default_export: bool,
    has_declare_keyword: bool,
    is_abstract: bool,
    extends_clause: string,
    implements_clauses: &[]string,
    type_parameters: &[]TypeParameterDeclarationStructure,
    decorators: &[]DecoratorStructure,
    properties: &[]PropertyDeclarationStructure,
    ctors: &[]ConstructorDeclarationStructure,
    get_accessors: &[]GetAccessorDeclarationStructure,
    set_accessors: &[]SetAccessorDeclarationStructure,
    methods: &[]MethodDeclarationStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class InterfaceDeclarationStructure {
    kind: StructureKind,
    name: string,
    is_exported: bool,
    is_default_export: bool,
    has_declare_keyword: bool,
    extends_clauses: &[]string,
    type_parameters: &[]TypeParameterDeclarationStructure,
    properties: &[]PropertySignatureStructure,
    methods: &[]MethodSignatureStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class TypeAliasDeclarationStructure {
    kind: StructureKind,
    name: string,
    is_exported: bool,
    has_declare_keyword: bool,
    type_parameters: &[]TypeParameterDeclarationStructure,
    type_text: string,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class EnumMemberStructure {
    kind: StructureKind,
    name: string,
    value: string,
    initializer: string,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class EnumDeclarationStructure {
    kind: StructureKind,
    name: string,
    is_const: bool,
    is_exported: bool,
    has_declare_keyword: bool,
    members: &[]EnumMemberStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class VariableDeclarationStructure {
    kind: StructureKind,
    name: string,
    type_text: string,
    initializer: string,
    has_exclamation_token: bool,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class VariableStatementStructure {
    kind: StructureKind,
    declaration_kind: VariableDeclarationKind,
    is_exported: bool,
    has_declare_keyword: bool,
    declarations: &[]VariableDeclarationStructure,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class ModuleDeclarationStructure {
    kind: StructureKind,
    name: string,
    declaration_kind: ModuleDeclarationKind,
    is_exported: bool,
    has_declare_keyword: bool,
    statements: string,
    docs: &[]JSDocStructure,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export class SourceFileStructure {
    kind: StructureKind,
    imports: &[]ImportDeclarationStructure,
    exports: &[]ExportDeclarationStructure,
    type_aliases: &[]TypeAliasDeclarationStructure,
    interfaces: &[]InterfaceDeclarationStructure,
    enums: &[]EnumDeclarationStructure,
    classes: &[]ClassDeclarationStructure,
    functions: &[]FunctionDeclarationStructure,
    variable_statements: &[]VariableStatementStructure,
    statements: string,
    fn write(writer: &mut CodeBlockWriter): !void;
}

export fn writeTypeParameters(writer: &mut CodeBlockWriter, type_params: &[]TypeParameterDeclarationStructure): !void;
export fn writeParameters(writer: &mut CodeBlockWriter, params: &[]ParameterDeclarationStructure): !void;
export class LineAndColumn {
    line: usize,
    column: usize,
}

export class CommentRange {
    pos: usize,
    end: usize,
    kind: SyntaxKind,
    has_trailing_newline: bool,
    is_jsdoc: bool,
    fn getText(source: string): string;
}

export class LineMap {
    line_starts: std.ArrayListUnmanaged(usize),
    fn build(alloc: std.mem.Allocator, text: string): !LineMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getLineCount(): usize;
    fn getLineAndColumnAtPos(pos: usize): LineAndColumn;
    fn getPosOfLineAndColumn(line: usize, column: usize, text_len: usize): usize;
    fn getLineStartPos(pos: usize): usize;
    fn getLineNumberAtPos(pos: usize): usize;
    fn getLineText(text: string, line: usize): string;
}

export class Token {
    kind: SyntaxKind,
    full_start: usize,
    start: usize,
    end: usize,
    line: u32,
    column: u32,
    flags: u32,
    fn getText(source: string): string;
    fn getFullText(source: string): string;
    fn hasPrecedingLineBreak(): bool;
    fn hasPrecedingJsDoc(): bool;
    fn isUnterminated(): bool;
}

export class ScanResult {
    tokens: std.ArrayListUnmanaged(Token),
    comments: std.ArrayListUnmanaged(CommentRange),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Scanner {
    text: string,
    pos: usize,
    line: u32,
    line_start: usize,
    template_brace_stack: [64]u32,
    template_depth: usize,
    fn init(text: string): Scanner;
    fn peek(offset: usize): u8;
    fn advance(_: auto): u8;
    fn currentColumn(): u32;
    fn scanAll(_: auto, alloc: std.mem.Allocator): !ScanResult;
    fn nextToken(_: auto, alloc: std.mem.Allocator, comments: &mut std.ArrayListUnmanaged(CommentRange)): !Token;
    fn scanStringLiteral(_: auto, quote: u8, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token;
    fn scanTemplateLiteral(_: auto, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token;
    fn scanTemplateContinuation(_: auto, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token;
    fn scanNumberLiteral(_: auto, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token;
    fn scanPunctuation(_: auto, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, flags: u32): Token;
}

export class ParseDiagnostic {
    pos: usize,
    length: usize,
    line: usize,
    column: usize,
    code: u32,
    message: string,
}

export class AstNode {
    kind: SyntaxKind,
    parent: NodeId,
    full_start: usize,
    start: usize,
    end: usize,
    modifier_flags: u32,
    node_flags: u32,
    name_node: NodeId,
    type_node: NodeId,
    extra_node: NodeId,
    aux_node: NodeId,
    operator_kind: SyntaxKind,
    children_start: u32,
    children_count: u32,
}

export class AstTree {
    alloc: std.mem.Allocator,
    source_text: []u8,
    line_map: LineMap,
    nodes: std.ArrayListUnmanaged(AstNode),
    children_pool: std.ArrayListUnmanaged(NodeId),
    comments: std.ArrayListUnmanaged(CommentRange),
    diagnostics: std.ArrayListUnmanaged(ParseDiagnostic),
    root_id: NodeId,
    fn init(alloc: std.mem.Allocator, text: string): !AstTree;
    fn deinit(_: auto);
    fn addNode(_: auto, node: AstNode): !NodeId;
    fn setChildren(_: auto, parent_id: NodeId, child_ids: &[]NodeId): !void;
    fn setChild1(_: auto, parent_id: NodeId, a: NodeId): !void;
    fn setChild2(_: auto, parent_id: NodeId, a: NodeId, b: NodeId): !void;
    fn getNode(id: NodeId): AstNode?;
    fn getNodePtr(_: auto, id: NodeId): (&mut AstNode)?;
    fn getChildIds(id: NodeId): &[]NodeId;
    fn getRootNode(_: auto): Node?;
    fn getNodeCount(): usize;
    fn getSourceText(): string;
    fn getLineAndColumnAtPos(pos: usize): LineAndColumn;
    fn getPosOfLineAndColumn(line: usize, column: usize): usize;
}

export class Node {
    tree: &mut AstTree,
    id: NodeId,
    fn isValid(): bool;
    fn raw(): AstNode;
    fn getKind(): SyntaxKind;
    fn getKindName(): string;
    fn getPos(): usize;
    fn getStart(): usize;
    fn getEnd(): usize;
    fn getWidth(): usize;
    fn getFullWidth(): usize;
    fn getText(): string;
    fn getFullText(): string;
    fn getStartLineNumber(): usize;
    fn getEndLineNumber(): usize;
    fn getStartLinePos(): usize;
    fn getModifierFlags(): u32;
    fn getNodeFlags(): u32;
    fn hasModifier(flag: u32): bool;
    fn hasNodeFlag(flag: u32): bool;
    fn getParent(): Node?;
    fn getParentIfKind(kind: SyntaxKind): Node?;
    fn getChildCount(): usize;
    fn getChildIds(): &[]NodeId;
    fn getChildAtIndex(index: usize): Node?;
    fn getFirstChild(): Node?;
    fn getLastChild(): Node?;
    fn getFirstChildByKind(kind: SyntaxKind): Node?;
    fn getChildren(alloc: std.mem.Allocator): ![]Node;
    fn getChildrenOfKind(alloc: std.mem.Allocator, kind: SyntaxKind): ![]Node;
    fn getChildIndex(): usize?;
    fn getNextSibling(): Node?;
    fn getPreviousSibling(): Node?;
    fn getDescendants(alloc: std.mem.Allocator): ![]Node;
    fn getDescendantsOfKind(alloc: std.mem.Allocator, kind: SyntaxKind): ![]Node;
    fn getFirstDescendantByKind(kind: SyntaxKind): Node?;
    fn getAncestors(alloc: std.mem.Allocator): ![]Node;
    fn getFirstAncestorByKind(kind: SyntaxKind): Node?;
    fn forEachDescendant(ctx: auto, comptime cb: (@TypeOf(ctx), Node) => bool): bool;
    fn getLeadingCommentRanges(alloc: std.mem.Allocator): ![]CommentRange;
    fn getTrailingCommentRanges(alloc: std.mem.Allocator): ![]CommentRange;
    fn getIndentationText(): string;
    fn getNameNode(): Node?;
    fn getTypeNode(): Node?;
    fn getExtraNode(): Node?;
    fn getAuxNode(): Node?;
    fn isSourceFile(): bool;
    fn isClassDeclaration(): bool;
    fn isInterfaceDeclaration(): bool;
    fn isFunctionDeclaration(): bool;
    fn isTypeAliasDeclaration(): bool;
    fn isEnumDeclaration(): bool;
    fn isEnumMember(): bool;
    fn isVariableStatement(): bool;
    fn isVariableDeclaration(): bool;
    fn isModuleDeclaration(): bool;
    fn isImportDeclaration(): bool;
    fn isImportSpecifier(): bool;
    fn isExportDeclaration(): bool;
    fn isExportSpecifier(): bool;
    fn isExportAssignment(): bool;
    fn isPropertyDeclaration(): bool;
    fn isPropertySignature(): bool;
    fn isMethodDeclaration(): bool;
    fn isMethodSignature(): bool;
    fn isConstructorDeclaration(): bool;
    fn isGetAccessorDeclaration(): bool;
    fn isSetAccessorDeclaration(): bool;
    fn isParameterDeclaration(): bool;
    fn isTypeParameterDeclaration(): bool;
    fn isDecorator(): bool;
    fn isIdentifier(): bool;
    fn isStringLiteral(): bool;
    fn isNumericLiteral(): bool;
    fn isCallExpression(): bool;
    fn isNewExpression(): bool;
    fn isPropertyAccessExpression(): bool;
    fn isBinaryExpression(): bool;
    fn isArrowFunction(): bool;
    fn isObjectLiteralExpression(): bool;
    fn isArrayLiteralExpression(): bool;
    fn isJSDoc(): bool;
    fn isReturnStatement(): bool;
    fn isIfStatement(): bool;
    fn isBlock(): bool;
}

export class ParserCursor {
    alloc: std.mem.Allocator,
    tree: &mut AstTree,
    tokens: &[]Token,
    idx: usize,
    depth: usize,
    fn peek(): Token;
    fn peekAt(offset: usize): Token;
    fn kind(): SyntaxKind;
    fn isEof(): bool;
    fn advance(_: auto): Token;
    fn prevEnd(): usize;
    fn eat(_: auto, k: SyntaxKind): bool;
    fn expect(_: auto, k: SyntaxKind, msg: string): !void;
    fn eatSemicolon(_: auto);
    fn addDiagnostic(_: auto, msg: string): !void;
    fn makeTokenNode(_: auto, tok: Token): !NodeId;
    fn parseIdentifierNode(_: auto): !NodeId;
    fn skipBalancedTokens(start_idx: usize, open_k: SyntaxKind, close_k: SyntaxKind): usize;
}

export fn parseTypeParameters(c: &mut ParserCursor, out: &mut std.ArrayListUnmanaged(NodeId)): !void;
export fn parseTypeNode(c: &mut ParserCursor): !NodeId;
export fn parseEntityName(c: &mut ParserCursor): !NodeId;
export class ParsedJsDocTag {
    tag_name: string,
    comment: string,
}

export class ParsedJsDoc {
    raw_text: string,
    description: []u8,
    tags: std.ArrayListUnmanaged(ParsedJsDocTag),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseJsDocComment(alloc: std.mem.Allocator, source: string, range: CommentRange): !ParsedJsDoc;
export fn parseImportDecl(c: &mut ParserCursor): !NodeId;
export fn parseExportDecl(c: &mut ParserCursor, is_type_only: bool): !NodeId;
export fn parseSourceFile(alloc: std.mem.Allocator, text: string): !AstTree;
export class Parser {
    alloc: std.mem.Allocator,
    tree: &mut AstTree,
    tokens: &[]Token,
    idx: usize,
    depth: usize,
    fn peek(): Token;
    fn peekAt(offset: usize): Token;
    fn kind(): SyntaxKind;
    fn isEof(): bool;
    fn advance(_: auto): Token;
    fn prevEnd(): usize;
    fn eat(_: auto, k: SyntaxKind): bool;
    fn expect(_: auto, k: SyntaxKind, msg: string): !void;
    fn eatSemicolon(_: auto);
    fn addDiagnostic(_: auto, msg: string): !void;
    fn makeTokenNode(_: auto, tok: Token): !NodeId;
    fn parseIdentifierNode(_: auto): !NodeId;
    fn parseRoot(_: auto): !void;
    fn parseStatement(_: auto): !NodeId;
    fn startsDeclaration(): bool;
    fn skipBalancedTokens(start_idx: usize, open_k: SyntaxKind, close_k: SyntaxKind): usize;
    fn parseDecorators(_: auto, out: &mut std.ArrayListUnmanaged(NodeId)): !void;
    fn parseDecoratedOrModifiedDeclaration(_: auto): !NodeId;
    fn parseImportDeclaration(_: auto): !NodeId;
    fn parseExportDeclaration(_: auto, is_type_only: bool): !NodeId;
    fn parseExportAssignment(_: auto, is_equals: bool): !NodeId;
    fn parseTypeParameters(_: auto, out: &mut std.ArrayListUnmanaged(NodeId)): !void;
    fn parseParameters(_: auto, out: &mut std.ArrayListUnmanaged(NodeId)): !void;
    fn parseBindingName(_: auto): !NodeId;
    fn parseFunctionDeclaration(_: auto, full_start: usize, start: usize, mod_flags: u32, decorators: &[]NodeId): !NodeId;
    fn parseClassDeclaration(_: auto, full_start: usize, start: usize, mod_flags: u32, decorators: &[]NodeId): !NodeId;
    fn parseClassMember(_: auto): !NodeId;
    fn parsePropertyName(_: auto): !NodeId;
    fn parseIndexSignature(_: auto, full_start: usize, start: usize, mod_flags: u32): !NodeId;
    fn parseInterfaceDeclaration(_: auto, full_start: usize, start: usize, mod_flags: u32): !NodeId;
    fn parseTypeMember(_: auto): !NodeId;
    fn parseTypeAliasDeclaration(_: auto, full_start: usize, start: usize, mod_flags: u32): !NodeId;
    fn parseEnumDeclaration(_: auto, full_start: usize, start: usize, mod_flags: u32): !NodeId;
    fn parseModuleDeclaration(_: auto, full_start: usize, start: usize, mod_flags: u32): !NodeId;
    fn parseVariableStatement(_: auto, full_start: usize, start: usize, mod_flags: u32, decorators: &[]NodeId): !NodeId;
    fn parseVariableDeclarationList(_: auto): !NodeId;
    fn parseBlock(_: auto): !NodeId;
    fn parseIfStatement(_: auto): !NodeId;
    fn parseWhileStatement(_: auto): !NodeId;
    fn parseDoStatement(_: auto): !NodeId;
    fn parseForStatement(_: auto): !NodeId;
    fn parseSwitchStatement(_: auto): !NodeId;
    fn parseTryStatement(_: auto): !NodeId;
    fn parseReturnStatement(_: auto): !NodeId;
    fn parseThrowStatement(_: auto): !NodeId;
    fn parseBreakOrContinue(_: auto, k: SyntaxKind): !NodeId;
    fn parseSimpleKeywordStatement(_: auto, k: SyntaxKind): !NodeId;
    fn parseExpressionStatement(_: auto): !NodeId;
    fn parseExpression(_: auto): !NodeId;
    fn parseAssignmentExpression(_: auto): !NodeId;
    fn parseBinaryExpression(_: auto, min_prec: u8): !NodeId;
    fn parseUnaryExpression(_: auto): !NodeId;
    fn parseNewExpression(_: auto): !NodeId;
    fn parsePostfixExpression(_: auto): !NodeId;
    fn parseLeftHandSideExpression(_: auto): !NodeId;
    fn parseArgumentList(_: auto, out: &mut std.ArrayListUnmanaged(NodeId)): !void;
    fn looksLikeArrowFunction(): bool;
    fn parseArrowFunction(_: auto): !NodeId;
    fn parsePrimaryExpression(_: auto): !NodeId;
    fn parseTemplateExpression(_: auto): !NodeId;
    fn parseArrayLiteral(_: auto): !NodeId;
    fn parseObjectLiteral(_: auto): !NodeId;
    fn parseType(_: auto): !NodeId;
}

export fn nodeNameText(node: Node): string;
export fn nodeTypeText(node: Node): string?;
export fn nodeScope(node: Node): Scope?;
export fn collectJsDocs(alloc: std.mem.Allocator, node: Node): ![]ParsedJsDoc;
export class Decorator {
    node: Node,
    fn getText(): string;
    fn getExpression(): Node?;
    fn isDecoratorFactory(): bool;
    fn getName(): string;
    fn getFullName(): string;
    fn getArguments(alloc: std.mem.Allocator): ![]Node;
}

export class TypeParameterDeclaration {
    node: Node,
    fn getName(): string;
    fn getConstraint(): Node?;
    fn getDefault(): Node?;
    fn isConst(): bool;
    fn hasInModifier(): bool;
    fn hasOutModifier(): bool;
    fn getText(): string;
}

export class ParameterDeclaration {
    node: Node,
    fn getName(): string;
    fn getNameNode(): Node?;
    fn getTypeNode(): Node?;
    fn getTypeText(): string?;
    fn getInitializer(): Node?;
    fn hasInitializer(): bool;
    fn hasQuestionToken(): bool;
    fn isOptional(): bool;
    fn isRestParameter(): bool;
    fn isReadonly(): bool;
    fn isOverride(): bool;
    fn getScope(): Scope?;
    fn isParameterProperty(): bool;
    fn getText(): string;
    fn getDecorators(alloc: std.mem.Allocator): ![]Decorator;
}

export class PropertyDeclaration {
    node: Node,
    fn getName(): string;
    fn getNameNode(): Node?;
    fn getTypeNode(): Node?;
    fn getTypeText(): string?;
    fn getInitializer(): Node?;
    fn hasInitializer(): bool;
    fn hasQuestionToken(): bool;
    fn hasExclamationToken(): bool;
    fn isStatic(): bool;
    fn isReadonly(): bool;
    fn isAbstract(): bool;
    fn isOverride(): bool;
    fn hasDeclareKeyword(): bool;
    fn getScope(): Scope?;
    fn getText(): string;
    fn getDecorators(alloc: std.mem.Allocator): ![]Decorator;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
}

export class PropertySignature {
    node: Node,
    fn getName(): string;
    fn getTypeNode(): Node?;
    fn getTypeText(): string?;
    fn hasQuestionToken(): bool;
    fn isReadonly(): bool;
    fn getText(): string;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
}

export class MethodSignature {
    node: Node,
    fn getName(): string;
    fn hasQuestionToken(): bool;
    fn getReturnTypeNode(): Node?;
    fn getReturnTypeText(): string?;
    fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration;
    fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration;
    fn getText(): string;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
}

export class MethodDeclaration {
    node: Node,
    fn getName(): string;
    fn getReturnTypeNode(): Node?;
    fn getReturnTypeText(): string?;
    fn getBody(): Node?;
    fn getBodyText(): string?;
    fn hasQuestionToken(): bool;
    fn isStatic(): bool;
    fn isAsync(): bool;
    fn isGenerator(): bool;
    fn isAbstract(): bool;
    fn isOverride(): bool;
    fn getScope(): Scope?;
    fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration;
    fn getParameter(name: string): ParameterDeclaration?;
    fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration;
    fn getDecorators(alloc: std.mem.Allocator): ![]Decorator;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getText(): string;
}

export class ConstructorDeclaration {
    node: Node,
    fn getScope(): Scope?;
    fn getBody(): Node?;
    fn getBodyText(): string?;
    fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration;
    fn getParameter(name: string): ParameterDeclaration?;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getText(): string;
}

export class GetAccessorDeclaration {
    node: Node,
    fn getName(): string;
    fn getReturnTypeNode(): Node?;
    fn getReturnTypeText(): string?;
    fn getBody(): Node?;
    fn getBodyText(): string?;
    fn isStatic(): bool;
    fn isAbstract(): bool;
    fn getScope(): Scope?;
    fn getDecorators(alloc: std.mem.Allocator): ![]Decorator;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getText(): string;
}

export class SetAccessorDeclaration {
    node: Node,
    fn getName(): string;
    fn getBody(): Node?;
    fn getBodyText(): string?;
    fn isStatic(): bool;
    fn isAbstract(): bool;
    fn getScope(): Scope?;
    fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration;
    fn getDecorators(alloc: std.mem.Allocator): ![]Decorator;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getText(): string;
}

export class FunctionDeclaration {
    node: Node,
    fn getName(): string?;
    fn getNameNode(): Node?;
    fn isExported(): bool;
    fn isDefaultExport(): bool;
    fn hasDeclareKeyword(): bool;
    fn isAsync(): bool;
    fn isGenerator(): bool;
    fn isOverload(): bool;
    fn getReturnTypeNode(): Node?;
    fn getReturnTypeText(): string?;
    fn getBody(): Node?;
    fn getBodyText(): string?;
    fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration;
    fn getParameter(name: string): ParameterDeclaration?;
    fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getText(): string;
}

export class ClassDeclaration {
    node: Node,
    fn getName(): string?;
    fn getNameNode(): Node?;
    fn isExported(): bool;
    fn isDefaultExport(): bool;
    fn hasDeclareKeyword(): bool;
    fn isAbstract(): bool;
    fn getText(): string;
    fn getExtends(): Node?;
    fn getImplements(alloc: std.mem.Allocator): ![]Node;
    fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration;
    fn getDecorators(alloc: std.mem.Allocator): ![]Decorator;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getConstructors(alloc: std.mem.Allocator): ![]ConstructorDeclaration;
    fn getProperties(alloc: std.mem.Allocator): ![]PropertyDeclaration;
    fn getProperty(name: string): PropertyDeclaration?;
    fn getInstanceProperties(alloc: std.mem.Allocator): ![]PropertyDeclaration;
    fn getStaticProperties(alloc: std.mem.Allocator): ![]PropertyDeclaration;
    fn getMethods(alloc: std.mem.Allocator): ![]MethodDeclaration;
    fn getMethod(name: string): MethodDeclaration?;
    fn getStaticMethods(alloc: std.mem.Allocator): ![]MethodDeclaration;
    fn getInstanceMethods(alloc: std.mem.Allocator): ![]MethodDeclaration;
    fn getGetAccessors(alloc: std.mem.Allocator): ![]GetAccessorDeclaration;
    fn getSetAccessors(alloc: std.mem.Allocator): ![]SetAccessorDeclaration;
}

export class InterfaceDeclaration {
    node: Node,
    fn getName(): string;
    fn getNameNode(): Node?;
    fn isExported(): bool;
    fn isDefaultExport(): bool;
    fn hasDeclareKeyword(): bool;
    fn getText(): string;
    fn getExtends(alloc: std.mem.Allocator): ![]Node;
    fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getProperties(alloc: std.mem.Allocator): ![]PropertySignature;
    fn getProperty(name: string): PropertySignature?;
    fn getMethods(alloc: std.mem.Allocator): ![]MethodSignature;
    fn getMethod(name: string): MethodSignature?;
}

export class TypeAliasDeclaration {
    node: Node,
    fn getName(): string;
    fn getNameNode(): Node?;
    fn isExported(): bool;
    fn hasDeclareKeyword(): bool;
    fn getTypeNode(): Node?;
    fn getTypeText(): string;
    fn getTypeParameters(alloc: std.mem.Allocator): ![]TypeParameterDeclaration;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getText(): string;
}

export class EnumMember {
    node: Node,
    fn getName(): string;
    fn getInitializer(): Node?;
    fn hasInitializer(): bool;
    fn getValueText(): string?;
    fn getText(): string;
}

export class EnumDeclaration {
    node: Node,
    fn getName(): string;
    fn getNameNode(): Node?;
    fn isConstEnum(): bool;
    fn isExported(): bool;
    fn hasDeclareKeyword(): bool;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
    fn getText(): string;
    fn getMembers(alloc: std.mem.Allocator): ![]EnumMember;
    fn getMember(name: string): EnumMember?;
}

export class VariableDeclaration {
    node: Node,
    fn getName(): string;
    fn getNameNode(): Node?;
    fn getTypeNode(): Node?;
    fn getTypeText(): string?;
    fn getInitializer(): Node?;
    fn hasInitializer(): bool;
    fn hasExclamationToken(): bool;
    fn getText(): string;
}

export class VariableStatement {
    node: Node,
    fn isExported(): bool;
    fn hasDeclareKeyword(): bool;
    fn getDeclarationList(): Node?;
    fn getText(): string;
    fn getDeclarationKind(): VariableDeclarationKind;
    fn getDeclarationKindKeyword(): string;
    fn getDeclarations(alloc: std.mem.Allocator): ![]VariableDeclaration;
    fn getJsDocs(alloc: std.mem.Allocator): ![]ParsedJsDoc;
}

export class ModuleDeclaration {
    node: Node,
    fn getName(): string;
    fn isExported(): bool;
    fn hasDeclareKeyword(): bool;
    fn getDeclarationKind(): ModuleDeclarationKind;
    fn getBody(): Node?;
    fn getText(): string;
    fn getStatements(alloc: std.mem.Allocator): ![]Node;
}

export fn stripQuotes(raw: string): string;
export class ImportSpecifier {
    node: Node,
    fn getName(): string;
    fn getAliasNode(): Node?;
    fn getAlias(): string?;
    fn getLocalName(): string;
    fn isTypeOnly(): bool;
    fn getText(): string;
}

export class ImportDeclaration {
    node: Node,
    fn getModuleSpecifier(): Node?;
    fn getModuleSpecifierValue(): string;
    fn isModuleSpecifierRelative(): bool;
    fn isTypeOnly(): bool;
    fn getDefaultImport(): Node?;
    fn getDefaultImportName(): string?;
    fn hasDefaultImport(): bool;
    fn getNamespaceImport(): Node?;
    fn getNamespaceImportName(): string?;
    fn hasNamespaceImport(): bool;
    fn getNamedImports(alloc: std.mem.Allocator): ![]ImportSpecifier;
    fn hasNamedImports(): bool;
    fn isSideEffectOnly(): bool;
    fn getText(): string;
}

export class ExportSpecifier {
    node: Node,
    fn getName(): string;
    fn getAliasNode(): Node?;
    fn getAlias(): string?;
    fn getExportedName(): string;
    fn isTypeOnly(): bool;
    fn getText(): string;
}

export class ExportDeclaration {
    node: Node,
    fn getModuleSpecifier(): Node?;
    fn hasModuleSpecifier(): bool;
    fn getModuleSpecifierValue(): string?;
    fn isTypeOnly(): bool;
    fn getNamespaceExport(): Node?;
    fn isNamespaceExport(): bool;
    fn hasNamedExports(): bool;
    fn getNamedExports(alloc: std.mem.Allocator): ![]ExportSpecifier;
    fn getText(): string;
}

export class ExportAssignment {
    node: Node,
    fn isExportEquals(): bool;
    fn getExpression(): Node?;
    fn getExpressionText(): string;
    fn getText(): string;
}

export fn resolveModuleSpecifier(alloc: std.mem.Allocator, fs: &InMemoryFileSystemHost, from_file_path: string, specifier: string, base_url: string): !([]u8)?;
export class Identifier {
    node: Node,
    fn getText(): string;
    fn getName(): string;
    fn getStart(): usize;
    fn getEnd(): usize;
}

export class StringLiteral {
    node: Node,
    fn getText(): string;
    fn getLiteralValue(): string;
    fn isSingleQuoted(): bool;
}

export class NumericLiteral {
    node: Node,
    fn getText(): string;
    fn getLiteralValue(): f64?;
    fn getIntValue(): i64?;
}

export class CallExpression {
    node: Node,
    fn getExpression(): Node?;
    fn getCalleeText(): string;
    fn getArguments(alloc: std.mem.Allocator): ![]Node;
    fn getArgumentCount(): usize;
    fn getText(): string;
}

export class NewExpression {
    node: Node,
    fn getExpression(): Node?;
    fn getArguments(alloc: std.mem.Allocator): ![]Node;
    fn getText(): string;
}

export class PropertyAccessExpression {
    node: Node,
    fn getExpression(): Node?;
    fn getNameNode(): Node?;
    fn getName(): string;
    fn hasQuestionDotToken(): bool;
    fn getText(): string;
}

export class ElementAccessExpression {
    node: Node,
    fn getExpression(): Node?;
    fn getArgumentExpression(): Node?;
    fn getText(): string;
}

export class BinaryExpression {
    node: Node,
    fn getLeft(): Node?;
    fn getRight(): Node?;
    fn getOperatorKind(): SyntaxKind;
    fn getOperatorText(): string;
    fn getText(): string;
}

export class ArrowFunction {
    node: Node,
    fn isAsync(): bool;
    fn getReturnTypeNode(): Node?;
    fn getBody(): Node?;
    fn isExpressionBody(): bool;
    fn getParameters(alloc: std.mem.Allocator): ![]ParameterDeclaration;
    fn getText(): string;
}

export class PropertyAssignment {
    node: Node,
    fn getName(): string;
    fn getInitializer(): Node?;
    fn getText(): string;
}

export class ObjectLiteralExpression {
    node: Node,
    fn getProperties(alloc: std.mem.Allocator): ![]Node;
    fn getProperty(name: string): Node?;
    fn getText(): string;
}

export class ArrayLiteralExpression {
    node: Node,
    fn getElements(alloc: std.mem.Allocator): ![]Node;
    fn getElementCount(): usize;
    fn getText(): string;
}

export class TypeNode {
    node: Node,
    fn getKind(): SyntaxKind;
    fn getText(): string;
    fn isUnionType(): bool;
    fn isIntersectionType(): bool;
    fn isArrayType(): bool;
    fn isTupleType(): bool;
    fn isTypeReference(): bool;
    fn isFunctionType(): bool;
    fn isTypeLiteral(): bool;
    fn isLiteralType(): bool;
    fn getTypeName(): string;
    fn getElementTypeNode(): TypeNode?;
    fn getTypeArguments(alloc: std.mem.Allocator): ![]TypeNode;
    fn getUnionOrIntersectionTypes(alloc: std.mem.Allocator): ![]TypeNode;
}

export class ManipulationSettings {
    indentation_text: IndentationText,
    new_line_kind: NewLineKind,
    quote_kind: QuoteKind,
    use_prefix_and_suffix_text_for_rename: bool,
    use_trailing_commas: bool,
    insert_space_after_opening_and_before_closing_nonempty_braces: bool,
    fn getIndentationText(): string;
    fn getNewLineKindAsString(): string;
    fn getQuoteKind(): QuoteKind;
    fn toWriterOptions(): CodeBlockWriterOptions;
}

export class FormatCodeSettings {
    indent_size: usize,
    convert_tabs_to_spaces: bool,
    new_line_character: string,
    trim_trailing_whitespace: bool,
    ensure_new_line_at_eof: bool,
    insert_space_after_comma_delimiter: bool,
    insert_space_after_semicolon_in_for_statements: bool,
    insert_space_before_and_after_binary_operators: bool,
    insert_space_after_keywords_in_control_flow_statements: bool,
    insert_space_after_opening_and_before_closing_nonempty_braces: bool,
    semicolons: bool,
    fn fromManipulationSettings(ms: ManipulationSettings): FormatCodeSettings;
}

export class TextRange {
    start: usize,
    end: usize,
    fn length(): usize;
    fn overlaps(other: TextRange): bool;
}

export class TextChange {
    start: usize,
    end: usize,
    new_text: string,
}

export fn replaceTextRange(alloc: std.mem.Allocator, source: string, start: usize, end: usize, replacement: string): ![]u8;
export fn insertTextAt(alloc: std.mem.Allocator, source: string, pos: usize, text: string): ![]u8;
export fn removeTextRange(alloc: std.mem.Allocator, source: string, start: usize, end: usize): ![]u8;
export fn applyTextChanges(alloc: std.mem.Allocator, source: string, changes: &[]TextChange): ![]u8;
export fn removeNodeFromText(alloc: std.mem.Allocator, source: string, node: Node): ![]u8;
export fn insertInsideBlockNode(alloc: std.mem.Allocator, source: string, container: Node, member_text: string, settings: ManipulationSettings): ![]u8;
export class RenameResult {
    new_text: []u8,
    occurrences_renamed: usize,
}

export fn renameSymbolInText(alloc: std.mem.Allocator, source: string, old_name: string, new_name: string): !RenameResult;
export fn formatSourceText(alloc: std.mem.Allocator, source: string, settings: FormatCodeSettings): ![]u8;
export fn organizeImportsInText(alloc: std.mem.Allocator, source: string, settings: ManipulationSettings): ![]u8;
export class TypeFlags {
}

export class SymbolFlags {
}

export enum DiagnosticCategory {
    Warning = 0,
    Error = 1,
    Suggestion = 2,
    Message = 3
}

export class Diagnostic {
    file_path: string,
    start: usize,
    length: usize,
    line: usize,
    column: usize,
    code: u32,
    category: DiagnosticCategory,
    message_text: string,
    fn getCode(): u32;
    fn getCategory(): DiagnosticCategory;
    fn getMessageText(): string;
    fn getStart(): usize;
    fn getLength(): usize;
    fn getLineNumber(): usize;
    fn getColumnNumber(): usize;
    fn getSourceFilePath(): string;
    fn format(alloc: std.mem.Allocator): !string;
}

export class Type {
    text: string,
    flags: u32,
    element_type: string,
    fn fromText(raw: string): Type;
    fn getText(): string;
    fn getFlags(): u32;
    fn isAny(): bool;
    fn isUnknown(): bool;
    fn isString(): bool;
    fn isStringLiteral(): bool;
    fn isNumber(): bool;
    fn isNumberLiteral(): bool;
    fn isBoolean(): bool;
    fn isBooleanLiteral(): bool;
    fn isVoid(): bool;
    fn isUndefined(): bool;
    fn isNull(): bool;
    fn isNever(): bool;
    fn isObject(): bool;
    fn isArray(): bool;
    fn isTuple(): bool;
    fn isUnion(): bool;
    fn isIntersection(): bool;
    fn isClass(): bool;
    fn isInterface(): bool;
    fn isEnum(): bool;
    fn isNullable(): bool;
    fn getArrayElementType(): Type?;
    fn getUnionTypes(alloc: std.mem.Allocator): ![]Type;
    fn isAssignableTo(target: Type): bool;
}

export class Symbol {
    name: string,
    flags: u32,
    file_path: string,
    node_id: NodeId,
    type_text: string,
    is_exported: bool,
    fn getName(): string;
    fn getFlags(): u32;
    fn getFilePath(): string;
    fn getDeclaredType(): Type;
    fn isExported(): bool;
}

export class Signature {
    name: string,
    param_names: &[]string,
    return_type: Type,
    fn getReturnType(): Type;
}

export class TypeChecker {
    alloc: std.mem.Allocator,
    symbols: std.ArrayListUnmanaged(Symbol),
    fn init(alloc: std.mem.Allocator): TypeChecker;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn indexSourceTree(_: auto, file_path: string, tree: &mut AstTree): !void;
    fn getSymbolByName(name: string): Symbol?;
    fn getSymbolInFile(file_path: string, name: string): Symbol?;
    fn getExportsOfFile(alloc: std.mem.Allocator, file_path: string): ![]Symbol;
    fn getTypeAtLocation(node: Node): Type;
    fn collectDiagnostics(alloc: std.mem.Allocator, file_path: string, tree: &mut AstTree, fs: &InMemoryFileSystemHost, base_url: string, no_implicit_any: bool, out: &mut std.ArrayListUnmanaged(Diagnostic)): !void;
}

export class CompilerOptions {
    target: ScriptTarget,
    module: ModuleKind,
    module_resolution: ModuleResolutionKind,
    strict: bool,
    no_implicit_any: bool,
    strict_null_checks: bool,
    declaration: bool,
    declaration_map: bool,
    source_map: bool,
    emit_declaration_only: bool,
    no_emit: bool,
    remove_comments: bool,
    es_module_interop: bool,
    skip_lib_check: bool,
    out_dir: string,
    root_dir: string,
    base_url: string,
    fn isNoImplicitAny(): bool;
    fn isStrictNullChecks(): bool;
}

export class EmittedFile {
    file_path: []u8,
    text: []u8,
    write_byte_order_mark: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getFilePath(): string;
    fn getText(): string;
}

export class MemoryEmitResult {
    alloc: std.mem.Allocator,
    emit_skipped: bool,
    files: std.ArrayListUnmanaged(EmittedFile),
    diagnostics: std.ArrayListUnmanaged(Diagnostic),
    fn init(alloc: std.mem.Allocator): MemoryEmitResult;
    fn deinit(_: auto);
    fn getEmitSkipped(): bool;
    fn getFiles(): &[]EmittedFile;
    fn getDiagnostics(): &[]Diagnostic;
}

export fn computeEmitFilePath(alloc: std.mem.Allocator, source_path: string, opts: CompilerOptions, ext: string): ![]u8;
export fn emitJavaScript(alloc: std.mem.Allocator, tree: &mut AstTree, opts: CompilerOptions): ![]u8;
export fn emitDeclarationFile(alloc: std.mem.Allocator, tree: &mut AstTree): ![]u8;
export fn parseCompilerOptionsFromTsConfig(json_text: string): CompilerOptions;
export class ExportedDeclarationEntry {
    name: string,
    node: Node,
}

export class SourceFile {
    alloc: std.mem.Allocator,
    file_path: []u8,
    tree: AstTree,
    script_kind: ScriptKind,
    is_saved: bool,
    manipulation_settings: ManipulationSettings,
    fn init(alloc: std.mem.Allocator, file_path: string, source_text: string, settings: ManipulationSettings): !SourceFile;
    fn deinit(_: auto);
    fn getFilePath(): string;
    fn getBaseName(): string;
    fn getBaseNameWithoutExtension(): string;
    fn getExtension(): string;
    fn getDirectoryPath(): string;
    fn getScriptKind(): ScriptKind;
    fn isDeclarationFile(): bool;
    fn isSaved(): bool;
    fn getFullText(): string;
    fn getText(): string;
    fn getLineCount(): usize;
    fn getLineAndColumnAtPos(pos: usize): LineAndColumn;
    fn getPosOfLineAndColumn(line: usize, col: usize): usize;
    fn getRootNode(_: auto): Node?;
    fn getStatements(_: auto, alloc: std.mem.Allocator): ![]Node;
    fn getDescendantsOfKind(_: auto, alloc: std.mem.Allocator, kind: SyntaxKind): ![]Node;
    fn getFirstDescendantByKind(_: auto, kind: SyntaxKind): Node?;
    fn getImportDeclarations(_: auto, alloc: std.mem.Allocator): ![]ImportDeclaration;
    fn getImportDeclaration(_: auto, module_specifier: string): ImportDeclaration?;
    fn getExportDeclarations(_: auto, alloc: std.mem.Allocator): ![]ExportDeclaration;
    fn getExportAssignments(_: auto, alloc: std.mem.Allocator): ![]ExportAssignment;
    fn getClasses(_: auto, alloc: std.mem.Allocator): ![]ClassDeclaration;
    fn getClass(_: auto, name: string): ClassDeclaration?;
    fn getClassOrThrow(_: auto, name: string): ClassDeclaration ! TsMorphErr;
    fn getInterfaces(_: auto, alloc: std.mem.Allocator): ![]InterfaceDeclaration;
    fn getInterface(_: auto, name: string): InterfaceDeclaration?;
    fn getInterfaceOrThrow(_: auto, name: string): InterfaceDeclaration ! TsMorphErr;
    fn getFunctions(_: auto, alloc: std.mem.Allocator): ![]FunctionDeclaration;
    fn getFunction(_: auto, name: string): FunctionDeclaration?;
    fn getFunctionOrThrow(_: auto, name: string): FunctionDeclaration ! TsMorphErr;
    fn getEnums(_: auto, alloc: std.mem.Allocator): ![]EnumDeclaration;
    fn getEnum(_: auto, name: string): EnumDeclaration?;
    fn getEnumOrThrow(_: auto, name: string): EnumDeclaration ! TsMorphErr;
    fn getTypeAliases(_: auto, alloc: std.mem.Allocator): ![]TypeAliasDeclaration;
    fn getTypeAlias(_: auto, name: string): TypeAliasDeclaration?;
    fn getTypeAliasOrThrow(_: auto, name: string): TypeAliasDeclaration ! TsMorphErr;
    fn getVariableStatements(_: auto, alloc: std.mem.Allocator): ![]VariableStatement;
    fn getVariableDeclarations(_: auto, alloc: std.mem.Allocator): ![]VariableDeclaration;
    fn getVariableDeclaration(_: auto, name: string): VariableDeclaration?;
    fn getModules(_: auto, alloc: std.mem.Allocator): ![]ModuleDeclaration;
    fn getModule(_: auto, name: string): ModuleDeclaration?;
    fn getExportedDeclarations(_: auto, alloc: std.mem.Allocator): ![]ExportedDeclarationEntry;
    fn replaceWithText(_: auto, new_text: string): !void;
    fn insertText(_: auto, pos: usize, text: string): !void;
    fn replaceText(_: auto, start: usize, end: usize, text: string): !void;
    fn removeText(_: auto, start: usize, end: usize): !void;
    fn applyTextChanges(_: auto, changes: &[]TextChange): !void;
    fn addStatements(_: auto, statements_text: string): !void;
    fn appendDeclarationText(_: auto, decl_text: string): !void;
    fn addImportDeclaration(_: auto, structure: ImportDeclarationStructure): !void;
    fn removeImportDeclaration(_: auto, module_specifier: string): !bool;
    fn addExportDeclaration(_: auto, structure: ExportDeclarationStructure): !void;
    fn addExportAssignment(_: auto, structure: ExportAssignmentStructure): !void;
    fn addFunction(_: auto, structure: FunctionDeclarationStructure): !void;
    fn removeFunction(_: auto, name: string): !bool;
    fn addClass(_: auto, structure: ClassDeclarationStructure): !void;
    fn removeClass(_: auto, name: string): !bool;
    fn addClassProperty(_: auto, class_name: string, prop: PropertyDeclarationStructure): !bool;
    fn addClassMethod(_: auto, class_name: string, method: MethodDeclarationStructure): !bool;
    fn addInterface(_: auto, structure: InterfaceDeclarationStructure): !void;
    fn removeInterface(_: auto, name: string): !bool;
    fn addInterfaceProperty(_: auto, interface_name: string, prop: PropertySignatureStructure): !bool;
    fn addTypeAlias(_: auto, structure: TypeAliasDeclarationStructure): !void;
    fn removeTypeAlias(_: auto, name: string): !bool;
    fn addEnum(_: auto, structure: EnumDeclarationStructure): !void;
    fn removeEnum(_: auto, name: string): !bool;
    fn addVariableStatement(_: auto, structure: VariableStatementStructure): !void;
    fn addModule(_: auto, structure: ModuleDeclarationStructure): !void;
    fn renameSymbol(_: auto, old_name: string, new_name: string): !usize;
    fn organizeImports(_: auto): !void;
    fn formatText(_: auto, settings_opt: FormatCodeSettings?): !void;
    fn saveToHost(_: auto, fs: &mut InMemoryFileSystemHost): !void;
    fn emitToMemory(_: auto, alloc: std.mem.Allocator, opts: CompilerOptions): !MemoryEmitResult;
}

export class Directory {
    fs: &mut InMemoryFileSystemHost,
    path: string,
    fn getPath(): string;
    fn getBaseName(): string;
    fn getParentPath(): string?;
    fn getParent(): Directory?;
    fn exists(): bool;
    fn isAncestorOf(other_path: string): bool;
    fn isDescendantOf(other_path: string): bool;
    fn getChildDirectoryPaths(alloc: std.mem.Allocator): ![][]u8;
    fn getChildFilePaths(alloc: std.mem.Allocator): ![][]u8;
    fn getDescendantFilePaths(alloc: std.mem.Allocator): ![]string;
    fn getDescendantDirectoryPaths(alloc: std.mem.Allocator): ![]string;
    fn createDirectory(alloc: std.mem.Allocator, relative_or_abs_path: string): ![]u8;
    fn writeFile(alloc: std.mem.Allocator, relative_or_abs_path: string, content: string): ![]u8;
    fn copy(alloc: std.mem.Allocator, dest_path: string): ![]u8;
    fn move(alloc: std.mem.Allocator, dest_path: string): ![]u8;
    fn delete(): !void;
    fn getRelativePathTo(alloc: std.mem.Allocator, target_path: string): !string;
    fn getRelativePathAsModuleSpecifierTo(alloc: std.mem.Allocator, target_file_path: string): !string;
}

export class ProjectOptions {
    compiler_options: CompilerOptions,
    manipulation_settings: ManipulationSettings,
    use_in_memory_file_system: bool,
    ts_config_file_path: string,
    skip_adding_files_from_ts_config: bool,
}

export class SourceFileCreateOptions {
    overwrite: bool,
}

export class ReferenceMatch {
    file_path: string,
    start: usize,
    end: usize,
    line: usize,
    column: usize,
}

export class Project {
    alloc: std.mem.Allocator,
    fs: InMemoryFileSystemHost,
    compiler_options: CompilerOptions,
    manipulation_settings: ManipulationSettings,
    source_files: std.ArrayListUnmanaged(*SourceFile),
    type_checker: TypeChecker,
    fn init(alloc: std.mem.Allocator, opts: ProjectOptions): !Project;
    fn initDefault(alloc: std.mem.Allocator): !Project;
    fn deinit(_: auto);
    fn getFileSystem(_: auto): &mut InMemoryFileSystemHost;
    fn getCompilerOptions(): CompilerOptions;
    fn setCompilerOptions(_: auto, opts: CompilerOptions);
    fn getManipulationSettings(): ManipulationSettings;
    fn setManipulationSettings(_: auto, settings: ManipulationSettings);
    fn loadTsConfigFromHost(_: auto, config_path: string): !void;
    fn findSourceFileIndex(norm_path: string): usize?;
    fn createSourceFile(_: auto, file_path: string, source_text: string, opts: SourceFileCreateOptions): !&mut SourceFile;
    fn addSourceFileAtPath(_: auto, file_path: string): !&mut SourceFile;
    fn addSourceFileAtPathIfExists(_: auto, file_path: string): !(&mut SourceFile)?;
    fn addSourceFilesAtPaths(_: auto, alloc: std.mem.Allocator, patterns: &[]string): ![]&mut SourceFile;
    fn getSourceFile(_: auto, path_or_name: string): (&mut SourceFile)?;
    fn getSourceFileOrThrow(_: auto, path_or_name: string): &mut SourceFile ! TsMorphErr;
    fn getSourceFiles(): &[]&mut SourceFile;
    fn getSourceFileCount(): usize;
    fn removeSourceFile(_: auto, file_path: string): bool;
    fn createDirectory(_: auto, dir_path: string): !Directory;
    fn getDirectory(_: auto, dir_path: string): Directory?;
    fn getDirectoryOrThrow(_: auto, dir_path: string): Directory ! TsMorphErr;
    fn getDirectories(_: auto, alloc: std.mem.Allocator): ![]Directory;
    fn saveSync(_: auto): !void;
    fn getTypeChecker(_: auto): !&mut TypeChecker;
    fn getPreEmitDiagnostics(_: auto, alloc: std.mem.Allocator): ![]Diagnostic;
    fn formatDiagnostics(alloc: std.mem.Allocator, diags: &[]Diagnostic): !string;
    fn emitToMemory(_: auto, alloc: std.mem.Allocator): !MemoryEmitResult;
    fn emit(_: auto, alloc: std.mem.Allocator): !MemoryEmitResult;
    fn renameSymbolAcrossProject(_: auto, old_name: string, new_name: string): !usize;
    fn organizeAllImports(_: auto): !void;
}

export class PrintNodeOptions {
    new_line_kind: NewLineKind,
    indentation_text: IndentationText,
    quote_kind: QuoteKind,
    remove_comments: bool,
    omit_trailing_semicolon: bool,
    fn toWriterOptions(): CodeBlockWriterOptions;
}

export class StructureExtractor {
    arena: std.heap.ArenaAllocator,
    fn init(backing_alloc: std.mem.Allocator): StructureExtractor;
    fn deinit(_: auto);
    fn allocator(_: auto): std.mem.Allocator;
    fn extractDecorators(_: auto, node: Node): ![]DecoratorStructure;
    fn extractTypeParameters(_: auto, node: Node): ![]TypeParameterDeclarationStructure;
    fn extractParameters(_: auto, node: Node): ![]ParameterDeclarationStructure;
    fn extractImport(_: auto, imp: ImportDeclaration): !ImportDeclarationStructure;
    fn extractExport(_: auto, exp: ExportDeclaration): !ExportDeclarationStructure;
    fn extractExportAssignment(_: auto, ea: ExportAssignment): ExportAssignmentStructure;
    fn extractProperty(_: auto, prop: PropertyDeclaration): !PropertyDeclarationStructure;
    fn extractPropertySignature(_: auto, prop: PropertySignature): PropertySignatureStructure;
    fn extractMethodSignature(_: auto, m: MethodSignature): !MethodSignatureStructure;
    fn extractMethod(_: auto, m: MethodDeclaration): !MethodDeclarationStructure;
    fn extractConstructor(_: auto, ctor: ConstructorDeclaration): !ConstructorDeclarationStructure;
    fn extractGetAccessor(_: auto, ga: GetAccessorDeclaration): !GetAccessorDeclarationStructure;
    fn extractSetAccessor(_: auto, sa: SetAccessorDeclaration): !SetAccessorDeclarationStructure;
    fn extractFunction(_: auto, f: FunctionDeclaration): !FunctionDeclarationStructure;
    fn extractClass(_: auto, cls: ClassDeclaration): !ClassDeclarationStructure;
    fn extractInterface(_: auto, iface: InterfaceDeclaration): !InterfaceDeclarationStructure;
    fn extractTypeAlias(_: auto, ta: TypeAliasDeclaration): !TypeAliasDeclarationStructure;
    fn extractEnum(_: auto, en: EnumDeclaration): !EnumDeclarationStructure;
    fn extractVariableStatement(_: auto, vs: VariableStatement): !VariableStatementStructure;
    fn extractSourceFile(_: auto, sf: &mut SourceFile): !SourceFileStructure;
}

export fn printNode(alloc: std.mem.Allocator, node: Node, opts: PrintNodeOptions): ![]u8;
export fn printSourceFile(alloc: std.mem.Allocator, sf: &mut SourceFile, opts: PrintNodeOptions): ![]u8;
export class ReferenceEntry {
    file_path: string,
    start: usize,
    end: usize,
    line: usize,
    column: usize,
    is_definition: bool,
    is_write_access: bool,
    fn getFilePath(): string;
    fn getStart(): usize;
    fn getEnd(): usize;
    fn getLineNumber(): usize;
    fn getColumnNumber(): usize;
    fn isDefinition(): bool;
    fn isWriteAccess(): bool;
}

export fn findSymbolReferencesInFile(alloc: std.mem.Allocator, sf: &mut SourceFile, symbol_name: string): ![]ReferenceEntry;
export fn findSymbolReferencesInProject(alloc: std.mem.Allocator, project: &mut Project, symbol_name: string): ![]ReferenceEntry;
export fn extractInterfaceFromClass(alloc: std.mem.Allocator, sf: &mut SourceFile, class_name: string, interface_name: string): !([]u8)?;
export fn setDeclarationExported(sf: &mut SourceFile, name: string, exported: bool): !bool;
export fn sortClassMembers(alloc: std.mem.Allocator, sf: &mut SourceFile, class_name: string): !bool;
export fn convertFunctionToArrow(alloc: std.mem.Allocator, sf: &mut SourceFile, func_name: string): !bool;
export fn setInterfacePropertiesOptional(alloc: std.mem.Allocator, sf: &mut SourceFile, interface_name: string, optional: bool): !bool;
export fn addMissingReturnTypes(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export fn removeEmptyStatements(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export fn removeUnusedTopLevelVariables(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export class NodeQueryFilter {
    kind: SyntaxKind?,
    name_equals: string,
    text_contains: string,
    exported_only: bool,
    async_only: bool,
    static_only: bool,
    min_line: usize,
    max_line: usize,
    fn matches(node: Node): bool;
}

export fn queryNodes(alloc: std.mem.Allocator, sf: &mut SourceFile, filter: NodeQueryFilter): ![]Node;
export fn findCallsByCallee(alloc: std.mem.Allocator, sf: &mut SourceFile, callee_name: string): ![]CallExpression;
export fn findAllStringLiterals(alloc: std.mem.Allocator, sf: &mut SourceFile): ![]StringLiteral;
export class ImportEdge {
    from_file: string,
    to_file: []u8,
    specifier: string,
    is_type_only: bool,
}

export class DependencyCycle {
    files: []string,
}

export class DependencyGraph {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(string),
    edges: std.ArrayListUnmanaged(ImportEdge),
    fn build(alloc: std.mem.Allocator, project: &mut Project): !DependencyGraph;
    fn deinit(_: auto);
    fn getNodeCount(): usize;
    fn getEdgeCount(): usize;
    fn getDependenciesOf(alloc: std.mem.Allocator, file_path: string): ![]string;
    fn getDependentsOf(alloc: std.mem.Allocator, file_path: string): ![]string;
    fn indexOfNode(file_path: string): usize?;
    fn hasCircularDependency(alloc: std.mem.Allocator): !bool;
    fn dfsHasCycle(u: usize, color: []u8): bool;
    fn getTopologicalOrder(alloc: std.mem.Allocator): ![]string;
}

export class FileMetrics {
    file_path: string,
    total_lines: usize,
    code_lines: usize,
    blank_lines: usize,
    comment_count: usize,
    class_count: usize,
    interface_count: usize,
    function_count: usize,
    enum_count: usize,
    type_alias_count: usize,
    import_count: usize,
    export_count: usize,
    cyclomatic_complexity: usize,
    ast_node_count: usize,
}

export class ProjectMetrics {
    file_count: usize,
    total_lines: usize,
    code_lines: usize,
    blank_lines: usize,
    total_classes: usize,
    total_interfaces: usize,
    total_functions: usize,
    total_enums: usize,
    total_type_aliases: usize,
    total_cyclomatic_complexity: usize,
    total_ast_nodes: usize,
}

export fn computeFileMetrics(alloc: std.mem.Allocator, sf: &mut SourceFile): !FileMetrics;
export fn computeProjectMetrics(alloc: std.mem.Allocator, project: &mut Project): !ProjectMetrics;
export enum ApiDiffKind {
    Added,
    Removed,
    Modified
}

export class ApiDiffEntry {
    kind: ApiDiffKind,
    symbol_name: string,
    node_kind: SyntaxKind,
    is_breaking: bool,
}

export class ApiDiffReport {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ApiDiffEntry),
    fn init(alloc: std.mem.Allocator): ApiDiffReport;
    fn deinit(_: auto);
    fn hasBreakingChanges(): bool;
    fn getEntries(): &[]ApiDiffEntry;
}

export fn diffSourceFileApis(alloc: std.mem.Allocator, old_sf: &mut SourceFile, new_sf: &mut SourceFile): !ApiDiffReport;
export class PathMappingEntry {
    pattern: []u8,
    targets: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TsConfigData {
    alloc: std.mem.Allocator,
    extends_path: []u8,
    compiler_options: CompilerOptions,
    owned_out_dir: []u8,
    owned_root_dir: []u8,
    owned_base_url: []u8,
    include: std.ArrayListUnmanaged([]u8),
    exclude: std.ArrayListUnmanaged([]u8),
    files: std.ArrayListUnmanaged([]u8),
    paths: std.ArrayListUnmanaged(PathMappingEntry),
    fn init(alloc: std.mem.Allocator): TsConfigData;
    fn deinit(_: auto);
    fn resolvePathAlias(alloc: std.mem.Allocator, specifier: string): !([]u8)?;
    fn matchesFilePath(file_path: string): bool;
}

export fn stripJsoncComments(alloc: std.mem.Allocator, raw: string): ![]u8;
export fn parseTsConfigFull(alloc: std.mem.Allocator, raw_jsonc: string): !TsConfigData;
export fn loadTsConfigWithExtends(alloc: std.mem.Allocator, fs: &InMemoryFileSystemHost, config_path: string): !TsConfigData;
export fn serializeTsConfig(alloc: std.mem.Allocator, cfg: &TsConfigData): ![]u8;
export enum ScriptElementKind {
    Unknown,
    Keyword,
    Module,
    Class,
    Interface,
    Type,
    Enum,
    EnumMember,
    Variable,
    Function,
    MemberFunction,
    MemberVariable,
    MemberGetAccessor,
    MemberSetAccessor,
    Constructor,
    Parameter,
    Property
}

export class DefinitionInfo {
    file_path: string,
    name: string,
    kind: ScriptElementKind,
    start: usize,
    end: usize,
    line: usize,
    column: usize,
}

export class QuickInfo {
    kind: ScriptElementKind,
    name: string,
    display_text: []u8,
    documentation: []u8,
    start: usize,
    length: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CompletionEntry {
    name: string,
    kind: ScriptElementKind,
    sort_text: string,
    detail: string,
}

export class NavigationTreeItem {
    text: string,
    kind: ScriptElementKind,
    start: usize,
    end: usize,
    line: usize,
    depth: usize,
}

export class RenameLocation {
    file_path: string,
    start: usize,
    end: usize,
    line: usize,
    column: usize,
    prefix_text: string,
    suffix_text: string,
}

export class CodeFixAction {
    fix_name: string,
    description: string,
    file_path: string,
    start: usize,
    end: usize,
    replacement: string,
}

export class LanguageService {
    project: &mut Project,
    fn init(project: &mut Project): LanguageService;
    fn getWordAtPosition(alloc: std.mem.Allocator, sf: &mut SourceFile, pos: usize): !Token?;
    fn getDefinitionsAtPosition(_: auto, alloc: std.mem.Allocator, file_path: string, pos: usize): ![]DefinitionInfo;
    fn getDefinitionsByName(_: auto, alloc: std.mem.Allocator, symbol_name: string): ![]DefinitionInfo;
    fn getImplementationsByName(_: auto, alloc: std.mem.Allocator, target_name: string): ![]DefinitionInfo;
    fn getQuickInfoAtPosition(_: auto, alloc: std.mem.Allocator, file_path: string, pos: usize): !QuickInfo?;
    fn getCompletionsAtPosition(_: auto, alloc: std.mem.Allocator, file_path: string, pos: usize): ![]CompletionEntry;
    fn getNavigationTree(_: auto, alloc: std.mem.Allocator, file_path: string): ![]NavigationTreeItem;
    fn findRenameLocations(_: auto, alloc: std.mem.Allocator, file_path: string, pos: usize): ![]RenameLocation;
    fn getCodeFixesForFile(_: auto, alloc: std.mem.Allocator, file_path: string): ![]CodeFixAction;
}

export fn generateBarrelFile(alloc: std.mem.Allocator, project: &mut Project, dir_path: string, settings: ManipulationSettings): ![]u8;
export fn generateTypeGuard(alloc: std.mem.Allocator, iface: InterfaceDeclaration, settings: ManipulationSettings): ![]u8;
export fn generateBuilderClass(alloc: std.mem.Allocator, iface: InterfaceDeclaration, settings: ManipulationSettings): ![]u8;
export fn generateMockFactory(alloc: std.mem.Allocator, iface: InterfaceDeclaration, settings: ManipulationSettings): ![]u8;
export fn generateDtsBundle(alloc: std.mem.Allocator, project: &mut Project): ![]u8;
export class MappingEntry {
    generated_line: u32,
    generated_column: u32,
    source_index: u32,
    original_line: u32,
    original_column: u32,
    name_index: u32?,
}

export class OriginalPosition {
    source: string,
    line: u32,
    column: u32,
    name: string,
}

export fn encodeVlq(alloc: std.mem.Allocator, value: i32, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn decodeVlq(input: string, pos: &mut usize): i32?;
export class SourceMapGenerator {
    alloc: std.mem.Allocator,
    file: string,
    source_root: string,
    sources: std.ArrayListUnmanaged(string),
    names: std.ArrayListUnmanaged(string),
    mappings: std.ArrayListUnmanaged(MappingEntry),
    fn init(alloc: std.mem.Allocator, file: string): SourceMapGenerator;
    fn deinit(_: auto);
    fn addSource(_: auto, source_path: string): !u32;
    fn addName(_: auto, name: string): !u32;
    fn addMapping(_: auto, entry: MappingEntry): !void;
    fn encodeMappings(alloc: std.mem.Allocator): ![]u8;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn originalPositionFor(gen_line: u32, gen_col: u32): OriginalPosition?;
}

export fn decodeMappings(alloc: std.mem.Allocator, mappings_str: string): ![]MappingEntry;
export enum LintSeverity {
    Off,
    Warning,
    Error
}

export enum LintRuleId {
    NoExplicitAny,
    NoVar,
    NoEmptyBlock,
    NoDuplicateImports,
    NoDebugger,
    NoConsole,
    ExplicitReturnType,
    MaxParameters,
    MaxFileLines,
    NamingConvention,
    NoDoubleEquals,
    NoNonNullAssertion,
    NoEmptyInterface,
    NoNestedTernary
}

export class LintIssue {
    rule: LintRuleId,
    severity: LintSeverity,
    file_path: string,
    line: usize,
    column: usize,
    start: usize,
    end: usize,
    message: string,
    fn format(alloc: std.mem.Allocator): !string;
}

export class LintConfig {
    no_explicit_any: LintSeverity,
    no_var: LintSeverity,
    no_empty_block: LintSeverity,
    no_duplicate_imports: LintSeverity,
    no_debugger: LintSeverity,
    no_console: LintSeverity,
    explicit_return_type: LintSeverity,
    max_parameters: LintSeverity,
    max_parameters_limit: usize,
    max_file_lines: LintSeverity,
    max_file_lines_limit: usize,
    naming_convention: LintSeverity,
    no_double_equals: LintSeverity,
    no_non_null_assertion: LintSeverity,
    no_empty_interface: LintSeverity,
    no_nested_ternary: LintSeverity,
    fn strict(): LintConfig;
    fn recommended(): LintConfig;
}

export class LintReport {
    alloc: std.mem.Allocator,
    issues: std.ArrayListUnmanaged(LintIssue),
    error_count: usize,
    warning_count: usize,
    fn init(alloc: std.mem.Allocator): LintReport;
    fn deinit(_: auto);
    fn add(_: auto, issue: LintIssue): !void;
    fn getIssues(): &[]LintIssue;
    fn getErrorCount(): usize;
    fn getWarningCount(): usize;
    fn hasErrors(): bool;
    fn isClean(): bool;
    fn countByRule(rule: LintRuleId): usize;
    fn formatAll(alloc: std.mem.Allocator): !string;
}

export fn lintSourceFile(alloc: std.mem.Allocator, sf: &mut SourceFile, cfg: LintConfig, report: &mut LintReport): !void;
export fn lintProject(alloc: std.mem.Allocator, project: &mut Project, cfg: LintConfig): !LintReport;
export class AstDumpOptions {
    include_positions: bool,
    include_text: bool,
    include_flags: bool,
    max_depth: usize,
    max_text_preview: usize,
}

export fn dumpAstToJson(alloc: std.mem.Allocator, node: Node, opts: AstDumpOptions): ![]u8;
export fn dumpAstToTreeText(alloc: std.mem.Allocator, node: Node, opts: AstDumpOptions): ![]u8;
export fn dumpAstToSExpr(alloc: std.mem.Allocator, node: Node, max_depth: usize): ![]u8;
export fn computeAstStructuralHash(node: Node): u64;
export fn areAstNodesStructurallyEqual(a: Node, b: Node): bool;
export class SyntaxKindCount {
    kind: SyntaxKind,
    count: usize,
}

export fn computeSyntaxKindHistogram(alloc: std.mem.Allocator, sf: &mut SourceFile): ![]SyntaxKindCount;
export class BundleOptions {
    entry_file: string,
    emit_js: bool,
    include_banners: bool,
    generate_source_map: bool,
    out_file: string,
    compiler_options: CompilerOptions,
}

export class BundleResult {
    alloc: std.mem.Allocator,
    code: []u8,
    source_map_json: &[]u8,
    included_files: std.ArrayListUnmanaged(string),
    has_circular_dependency: bool,
    fn deinit(_: auto);
    fn getCode(): string;
    fn getSourceMapJson(): string;
    fn getIncludedFiles(): &[]string;
}

export fn bundleProject(alloc: std.mem.Allocator, project: &mut Project, opts: BundleOptions): !BundleResult;
export class JsDocParamInfo {
    name: string,
    type_annotation: string,
    description: string,
    is_optional: bool,
}

export class JsDocReturnInfo {
    type_annotation: string,
    description: string,
}

export class JsDocValidationIssue {
    file_path: string,
    symbol_name: string,
    line: usize,
    message: string,
}

export class JsDocCoverageReport {
    alloc: std.mem.Allocator,
    total_exported: usize,
    documented_exported: usize,
    issues: std.ArrayListUnmanaged(JsDocValidationIssue),
    fn init(alloc: std.mem.Allocator): JsDocCoverageReport;
    fn deinit(_: auto);
    fn coveragePercent(): f64;
    fn getIssues(): &[]JsDocValidationIssue;
}

export fn parseParamTagText(raw: string): JsDocParamInfo;
export fn parseReturnTagText(raw: string): JsDocReturnInfo;
export fn isDeprecatedJsDoc(doc: ParsedJsDoc): bool;
export fn getDeprecationMessage(doc: ParsedJsDoc): string?;
export fn validateJsDocCoverageForFile(alloc: std.mem.Allocator, sf: &mut SourceFile, report: &mut JsDocCoverageReport): !void;
export fn validateJsDocCoverageForProject(alloc: std.mem.Allocator, project: &mut Project): !JsDocCoverageReport;
export fn generateMarkdownDocsForFile(alloc: std.mem.Allocator, sf: &mut SourceFile): ![]u8;
export class TransformStats {
    files_visited: usize,
    files_modified: usize,
    edits_applied: usize,
}

export fn addJsExtensionsToRelativeImports(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export fn rewriteModuleSpecifier(alloc: std.mem.Allocator, sf: &mut SourceFile, old_specifier: string, new_specifier: string): !usize;
export fn convertVarToLet(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export fn upgradeLooseEquality(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export fn stripDebuggerStatements(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export fn convertEnumsToConstObjects(alloc: std.mem.Allocator, sf: &mut SourceFile): !usize;
export class TransformPipeline {
    convert_var_to_let: bool,
    upgrade_loose_equality: bool,
    strip_debugger: bool,
    add_js_extensions: bool,
    organize_imports: bool,
    format_text: bool,
    rewrite_from: string,
    rewrite_to: string,
    fn run(alloc: std.mem.Allocator, project: &mut Project): !TransformStats;
}

export class InheritanceEdge {
    file_path: string,
    child_name: string,
    parent_name: string,
    is_implements: bool,
}

export class InheritanceGraph {
    alloc: std.mem.Allocator,
    edges: std.ArrayListUnmanaged(InheritanceEdge),
    fn build(alloc: std.mem.Allocator, project: &mut Project): !InheritanceGraph;
    fn deinit(_: auto);
    fn getEdgeCount(): usize;
    fn getDirectBases(alloc: std.mem.Allocator, type_name: string): ![]string;
    fn getDirectSubtypes(alloc: std.mem.Allocator, base_name: string): ![]string;
    fn isSubtypeOf(derived: string, base: string): bool;
    fn isSubtypeRec(current: string, target: string, depth: usize): bool;
    fn getAllAncestors(alloc: std.mem.Allocator, type_name: string): ![]string;
    fn collectAncestorsRec(alloc: std.mem.Allocator, current: string, out: &mut std.ArrayListUnmanaged(string), depth: usize): !void;
}

export class CallEdge {
    file_path: string,
    caller: string,
    callee: string,
    line: usize,
}

export class CallGraph {
    alloc: std.mem.Allocator,
    edges: std.ArrayListUnmanaged(CallEdge),
    fn build(alloc: std.mem.Allocator, project: &mut Project): !CallGraph;
    fn deinit(_: auto);
    fn getEdgeCount(): usize;
    fn getCalleesOf(alloc: std.mem.Allocator, caller_name: string): ![]string;
    fn getCallersOf(alloc: std.mem.Allocator, callee_name: string): ![]string;
}

export class UnusedExportEntry {
    file_path: string,
    symbol_name: string,
    line: usize,
}

export fn findUnusedExportsInProject(alloc: std.mem.Allocator, project: &mut Project): ![]UnusedExportEntry;
export fn fixMissingImportsInFile(alloc: std.mem.Allocator, project: &mut Project, target_sf: &mut SourceFile): !usize;
export class TypeGuards {
    fn isSourceFile(n: Node): bool;
    fn isClassDeclaration(n: Node): bool;
    fn isClassExpression(n: Node): bool;
    fn isInterfaceDeclaration(n: Node): bool;
    fn isFunctionDeclaration(n: Node): bool;
    fn isFunctionExpression(n: Node): bool;
    fn isArrowFunction(n: Node): bool;
    fn isTypeAliasDeclaration(n: Node): bool;
    fn isEnumDeclaration(n: Node): bool;
    fn isEnumMember(n: Node): bool;
    fn isModuleDeclaration(n: Node): bool;
    fn isModuleBlock(n: Node): bool;
    fn isVariableStatement(n: Node): bool;
    fn isVariableDeclarationList(n: Node): bool;
    fn isVariableDeclaration(n: Node): bool;
    fn isConstructorDeclaration(n: Node): bool;
    fn isPropertyDeclaration(n: Node): bool;
    fn isPropertySignature(n: Node): bool;
    fn isMethodDeclaration(n: Node): bool;
    fn isMethodSignature(n: Node): bool;
    fn isGetAccessorDeclaration(n: Node): bool;
    fn isSetAccessorDeclaration(n: Node): bool;
    fn isCallSignatureDeclaration(n: Node): bool;
    fn isConstructSignatureDeclaration(n: Node): bool;
    fn isIndexSignatureDeclaration(n: Node): bool;
    fn isClassStaticBlockDeclaration(n: Node): bool;
    fn isParameterDeclaration(n: Node): bool;
    fn isTypeParameterDeclaration(n: Node): bool;
    fn isDecorator(n: Node): bool;
    fn isHeritageClause(n: Node): bool;
    fn isImportDeclaration(n: Node): bool;
    fn isImportClause(n: Node): bool;
    fn isNamespaceImport(n: Node): bool;
    fn isNamedImports(n: Node): bool;
    fn isImportSpecifier(n: Node): bool;
    fn isExportDeclaration(n: Node): bool;
    fn isNamedExports(n: Node): bool;
    fn isNamespaceExport(n: Node): bool;
    fn isExportSpecifier(n: Node): bool;
    fn isExportAssignment(n: Node): bool;
    fn isBlock(n: Node): bool;
    fn isEmptyStatement(n: Node): bool;
    fn isExpressionStatement(n: Node): bool;
    fn isIfStatement(n: Node): bool;
    fn isDoStatement(n: Node): bool;
    fn isWhileStatement(n: Node): bool;
    fn isForStatement(n: Node): bool;
    fn isForInStatement(n: Node): bool;
    fn isForOfStatement(n: Node): bool;
    fn isContinueStatement(n: Node): bool;
    fn isBreakStatement(n: Node): bool;
    fn isReturnStatement(n: Node): bool;
    fn isSwitchStatement(n: Node): bool;
    fn isCaseClause(n: Node): bool;
    fn isDefaultClause(n: Node): bool;
    fn isThrowStatement(n: Node): bool;
    fn isTryStatement(n: Node): bool;
    fn isCatchClause(n: Node): bool;
    fn isDebuggerStatement(n: Node): bool;
    fn isIdentifier(n: Node): bool;
    fn isPrivateIdentifier(n: Node): bool;
    fn isStringLiteral(n: Node): bool;
    fn isNumericLiteral(n: Node): bool;
    fn isBigIntLiteral(n: Node): bool;
    fn isNoSubstitutionTemplateLiteral(n: Node): bool;
    fn isTemplateExpression(n: Node): bool;
    fn isBooleanLiteral(n: Node): bool;
    fn isNullLiteral(n: Node): bool;
    fn isCallExpression(n: Node): bool;
    fn isNewExpression(n: Node): bool;
    fn isPropertyAccessExpression(n: Node): bool;
    fn isElementAccessExpression(n: Node): bool;
    fn isBinaryExpression(n: Node): bool;
    fn isConditionalExpression(n: Node): bool;
    fn isPrefixUnaryExpression(n: Node): bool;
    fn isPostfixUnaryExpression(n: Node): bool;
    fn isAwaitExpression(n: Node): bool;
    fn isTypeOfExpression(n: Node): bool;
    fn isAsExpression(n: Node): bool;
    fn isSatisfiesExpression(n: Node): bool;
    fn isNonNullExpression(n: Node): bool;
    fn isParenthesizedExpression(n: Node): bool;
    fn isObjectLiteralExpression(n: Node): bool;
    fn isArrayLiteralExpression(n: Node): bool;
    fn isPropertyAssignment(n: Node): bool;
    fn isShorthandPropertyAssignment(n: Node): bool;
    fn isSpreadAssignment(n: Node): bool;
    fn isSpreadElement(n: Node): bool;
    fn isTypeReference(n: Node): bool;
    fn isUnionTypeNode(n: Node): bool;
    fn isIntersectionTypeNode(n: Node): bool;
    fn isArrayTypeNode(n: Node): bool;
    fn isTupleTypeNode(n: Node): bool;
    fn isFunctionTypeNode(n: Node): bool;
    fn isTypeLiteral(n: Node): bool;
    fn isLiteralTypeNode(n: Node): bool;
    fn isConditionalTypeNode(n: Node): bool;
    fn isIndexedAccessTypeNode(n: Node): bool;
    fn isParenthesizedTypeNode(n: Node): bool;
    fn isTypeOperatorTypeNode(n: Node): bool;
    fn isTypeQuery(n: Node): bool;
    fn isDeclaration(n: Node): bool;
    fn isStatement(n: Node): bool;
    fn isExpression(n: Node): bool;
    fn isTypeNode(n: Node): bool;
    fn isClassElement(n: Node): bool;
    fn isTypeElement(n: Node): bool;
    fn isLiteral(n: Node): bool;
    fn isJsxNode(n: Node): bool;
    fn isJsDocNode(n: Node): bool;
    fn isFunctionLike(n: Node): bool;
    fn isExportable(n: Node): bool;
    fn isExported(n: Node): bool;
    fn isAmbient(n: Node): bool;
    fn isAsync(n: Node): bool;
    fn isStatic(n: Node): bool;
    fn isAbstract(n: Node): bool;
    fn isReadonly(n: Node): bool;
    fn hasName(n: Node): bool;
    fn hasTypeAnnotation(n: Node): bool;
    fn isStructureKind(kind: StructureKind, expected: StructureKind): bool;
}

