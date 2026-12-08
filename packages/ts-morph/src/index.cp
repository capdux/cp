// Source: npm/ts-morph@28.0.0 (https://github.com/dsherret/ts-morph, MIT) | Upstream LOC: 21890 -> CP LOC: 18119 (82.8%)
// Unified public exports for ts-morph TypeScript compiler wrapper & AST manipulation library.

export {
    SyntaxKind, ModifierFlags, NodeFlags, TokenFlags,
    ScriptKind, ScriptTarget, ModuleKind, ModuleResolutionKind,
    IndentationText, NewLineKind, QuoteKind, VariableDeclarationKind,
    Scope, ModuleDeclarationKind, scriptKindFromPath,
    syntaxKindName, keywordFromText, textFromSyntaxKind,
    isTriviaKind, isLiteralKind, isPunctuationKind, isKeywordKind,
    isReservedWord, isContextualKeyword, isIdentifierOrKeyword, isTokenKind,
    isModifierKind, modifierFlagFromKind, isAssignmentOperator,
    getBinaryOperatorPrecedence, isBinaryOperator, isRightAssociativeOperator,
    isPrefixUnaryOperator, isPostfixUnaryOperator, isKeywordTypeKind,
    isDeclarationKind, isStatementKind, isExpressionKind, isTypeNodeKind,
    isJsxKind, isJsDocKind, isClassElementKind, isTypeElementKind,
} from "./syntax_kind.cp";

export {
    TsMorphErr, TsMorphErrorKind, TsMorphError, ErrorBag, DiagnosticMessageChain,
    isBlankOrWhitespace, assertNotBlank, assertIndexInRange, assertIndexStrict,
    isValidTsIdentifier, assertValidIdentifier, formatNotFoundMessage,
    errorKindEquals, isValidFilePath, assertValidFilePath,
} from "./errors.cp";

export {
    CodeBlockWriterOptions, CommentChar, CodeBlockWriter, JsDocTagEntry,
    escapeStringLiteral, unescapeStringLiteral,
} from "./code_writer.cp";

export {
    RuntimeDirEntry, standardizePath, resolvePath, joinPaths,
    getDirName, getBaseName, getExtension, getBaseNameWithoutExtension,
    isAbsolutePath, isPathAncestor, getRelativePath, getRelativePathAsModuleSpecifier,
    matchGlob, VirtualFile, InMemoryFileSystemHost,
} from "./vfs.cp";

export {
    StructureKind, JSDocTagStructure, JSDocStructure, DecoratorStructure,
    TypeParameterDeclarationStructure, ParameterDeclarationStructure,
    ImportSpecifierStructure, ImportDeclarationStructure,
    ExportSpecifierStructure, ExportDeclarationStructure, ExportAssignmentStructure,
    PropertyDeclarationStructure, PropertySignatureStructure,
    MethodSignatureStructure, MethodDeclarationStructure, ConstructorDeclarationStructure,
    GetAccessorDeclarationStructure, SetAccessorDeclarationStructure,
    FunctionDeclarationStructure, ClassDeclarationStructure, InterfaceDeclarationStructure,
    TypeAliasDeclarationStructure, EnumMemberStructure, EnumDeclarationStructure,
    VariableDeclarationStructure, VariableStatementStructure, ModuleDeclarationStructure,
    SourceFileStructure, writeTypeParameters, writeParameters,
} from "./structures.cp";

export {
    LineAndColumn, CommentRange, LineMap, Token, ScanResult, Scanner,
} from "./scanner.cp";

export {
    NodeId, NO_NODE, ParseDiagnostic, AstNode, AstTree, Node,
} from "./ast_node.cp";

export {
    ParserCursor, parseTypeParameters, parseTypeNode, parseEntityName,
    ParsedJsDocTag, ParsedJsDoc, parseJsDocComment,
    parseImportDecl, parseExportDecl,
} from "./parser_types.cp";

export {
    parseSourceFile, Parser,
} from "./parser.cp";

export {
    nodeNameText, nodeTypeText, nodeScope, collectJsDocs,
    Decorator, TypeParameterDeclaration, ParameterDeclaration,
    PropertyDeclaration, PropertySignature, MethodSignature, MethodDeclaration,
    ConstructorDeclaration, GetAccessorDeclaration, SetAccessorDeclaration,
    FunctionDeclaration, ClassDeclaration, InterfaceDeclaration,
    TypeAliasDeclaration, EnumMember, EnumDeclaration,
    VariableDeclaration, VariableStatement, ModuleDeclaration,
} from "./ast_declarations.cp";

export {
    stripQuotes, ImportSpecifier, ImportDeclaration,
    ExportSpecifier, ExportDeclaration, ExportAssignment,
    resolveModuleSpecifier,
} from "./ast_modules.cp";

export {
    Identifier, StringLiteral, NumericLiteral, CallExpression, NewExpression,
    PropertyAccessExpression, ElementAccessExpression, BinaryExpression,
    ArrowFunction, PropertyAssignment, ObjectLiteralExpression,
    ArrayLiteralExpression, TypeNode,
} from "./ast_expressions.cp";

export {
    ManipulationSettings, FormatCodeSettings, TextRange, TextChange,
    replaceTextRange, insertTextAt, removeTextRange, applyTextChanges,
    removeNodeFromText, insertInsideBlockNode, RenameResult, renameSymbolInText,
    formatSourceText, organizeImportsInText,
} from "./manipulation.cp";

export {
    TypeFlags, SymbolFlags, DiagnosticCategory, Diagnostic,
    Type, Symbol, Signature, TypeChecker,
} from "./type_checker.cp";

export {
    CompilerOptions, EmittedFile, MemoryEmitResult,
    computeEmitFilePath, emitJavaScript, emitDeclarationFile,
    parseCompilerOptionsFromTsConfig,
} from "./emit.cp";

export {
    ExportedDeclarationEntry, SourceFile,
} from "./source_file.cp";

export {
    Directory,
} from "./directory.cp";

export {
    ProjectOptions, SourceFileCreateOptions, ReferenceMatch, Project,
} from "./project.cp";

export {
    PrintNodeOptions, StructureExtractor, printNode, printSourceFile,
} from "./structure_printers.cp";

export {
    ReferenceEntry, findSymbolReferencesInFile, findSymbolReferencesInProject,
    extractInterfaceFromClass, setDeclarationExported, sortClassMembers,
    convertFunctionToArrow, setInterfacePropertiesOptional,
    addMissingReturnTypes, removeEmptyStatements, removeUnusedTopLevelVariables,
} from "./refactor.cp";

export {
    NodeQueryFilter, queryNodes, findCallsByCallee, findAllStringLiterals,
    ImportEdge, DependencyCycle, DependencyGraph,
    FileMetrics, ProjectMetrics, computeFileMetrics, computeProjectMetrics,
    ApiDiffKind, ApiDiffEntry, ApiDiffReport, diffSourceFileApis,
} from "./ast_queries.cp";

export {
    PathMappingEntry, TsConfigData, stripJsoncComments,
    parseTsConfigFull, loadTsConfigWithExtends, serializeTsConfig,
} from "./tsconfig.cp";

export {
    ScriptElementKind, DefinitionInfo, QuickInfo, CompletionEntry,
    NavigationTreeItem, RenameLocation, CodeFixAction, LanguageService,
} from "./language_service.cp";

export {
    generateBarrelFile, generateTypeGuard, generateBuilderClass,
    generateMockFactory, generateDtsBundle,
} from "./code_generator.cp";

export {
    MappingEntry, OriginalPosition, encodeVlq, decodeVlq,
    SourceMapGenerator, decodeMappings,
} from "./source_map.cp";

export {
    LintSeverity, LintRuleId, LintIssue, LintConfig, LintReport,
    lintSourceFile, lintProject,
} from "./ast_validators.cp";

export {
    AstDumpOptions, dumpAstToJson, dumpAstToTreeText, dumpAstToSExpr,
    computeAstStructuralHash, areAstNodesStructurallyEqual,
    SyntaxKindCount, computeSyntaxKindHistogram,
} from "./ast_serializer.cp";

export {
    BundleOptions, BundleResult, bundleProject,
} from "./module_bundler.cp";

export {
    JsDocParamInfo, JsDocReturnInfo, JsDocValidationIssue, JsDocCoverageReport,
    parseParamTagText, parseReturnTagText, isDeprecatedJsDoc, getDeprecationMessage,
    validateJsDocCoverageForFile, validateJsDocCoverageForProject,
    generateMarkdownDocsForFile,
} from "./jsdoc_engine.cp";

export {
    TransformStats, addJsExtensionsToRelativeImports, rewriteModuleSpecifier,
    convertVarToLet, upgradeLooseEquality, stripDebuggerStatements,
    convertEnumsToConstObjects, TransformPipeline,
} from "./ast_transformer.cp";

export {
    InheritanceEdge, InheritanceGraph, CallEdge, CallGraph,
    UnusedExportEntry, findUnusedExportsInProject, fixMissingImportsInFile,
} from "./symbol_graph.cp";

export {
    TypeGuards,
} from "./type_guards.cp";
