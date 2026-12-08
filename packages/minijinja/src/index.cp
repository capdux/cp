// Source: crates.io/minijinja@3.1.0 (https://github.com/mitsuhiko/minijinja, Apache-2.0) | Upstream LOC: 28981 -> CP LOC: 23372 (80.6%)
//
// MiniJinja 3.1.0 — A powerful, minimal-dependency Jinja2-compatible template engine for CP.

const std = @import("std");

// Core errors, spans, and result types
export {
    Span,
    ErrorKind,
    DebugInfo,
    DebugLocal,
    UndefinedOrigin,
    MjError,
    appendSourceExcerpt,
    errorsMatch,
    Result,
    UnitResult,
} from "./error.cp";

// Syntax & whitespace configuration
export {
    WhitespaceConfig,
    Whitespace,
    DelimiterKind,
    DelimiterMatch,
    SyntaxConfig,
    SyntaxConfigBuilder,
    isValidDelimiter,
    startsWithAt,
    stripTrailingNewline,
    trimEndWhitespace,
    trimStartWhitespace,
    lstripBlockLine,
    trimSingleLeadingNewline,
} from "./syntax.cp";

// Utilities: AutoEscape, UndefinedBehavior, escaping, parsing
export {
    AutoEscapeKind,
    AutoEscape,
    UndefinedBehavior,
    endsWith,
    startsWith,
    endsWithIgnoreCase,
    startsWithIgnoreCase,
    eqIgnoreCase,
    cmpIgnoreCase,
    cmpBytes,
    indexOfSlice,
    lastIndexOfSlice,
    writeHtmlEscaped,
    escapeHtmlAlloc,
    needsMjHtmlEscape,
    writeJsonString,
    writeUrlEncoded,
    urlEncodeAlloc,
    unescapeString,
    parseHexDigits,
    parseIntLiteral,
    parseFloatLiteral,
    isIdentStart,
    isIdentContinue,
    countUtf8Chars,
    sliceUtf8Chars,
    checkValidUtf8,
    escapeHtmlStd,
} from "./utils.cp";

// Output writer & capture stack
export {
    CaptureMode,
    CaptureFrame,
    Output,
} from "./output.cp";

// Value system
export {
    ValueKind,
    NumberKind,
    StringType,
    UndefinedType,
    ObjectKind,
    MapEntry,
    SeqData,
    MapData,
    Value,
} from "./value/value_core.cp";

export {
    ValueList,
    ValueMap,
    Kwargs,
} from "./value/value_containers.cp";

export {
    asNumberF64,
    cmpValues,
    opEq,
    opNe,
    opLt,
    opLe,
    opGt,
    opGe,
    opNeg,
    opAdd,
    opSub,
    opMul,
    opDiv,
    opIntDiv,
    opRem,
    opPow,
    opStringConcat,
    appendSimpleString,
    appendReprString,
    opContains,
    opGetItem,
    opGetAttr,
    opSlice,
    coerceToStringAlloc,
} from "./value/value_ops.cp";

export {
    ObjectRepr,
    RangeObject,
    NamespaceObject,
    CyclerObject,
    JoinerObject,
    MergeObject,
    ModuleObject,
    StoredObject,
    ObjectStore,
} from "./value/value_object.cp";

export {
    SplitArgs,
    requireStr,
    requireI64,
    requireUsize,
    requireF64,
    requireBool,
    requireSeq,
    requireMap,
    checkExactArgs,
    checkArgRange,
} from "./value/value_argtypes.cp";

export {
    JsonSerializeOptions,
    writeValueJson,
    valueToJsonAlloc,
    valueToJson,
    valueToJsonPretty,
    JsonValueParser,
    valueFromJson,
} from "./value/value_serde.cp";

// Formatting & debug
export {
    writeFormattedValue,
    pprintValueAlloc,
    PrintfSpec,
    formatPrintfAlloc,
    appendFloatFixed,
} from "./formatting.cp";

export {
    SourceLoc,
    lineColFromOffset,
    extractSourceLine,
    countSourceLines,
    formatErrorReport,
    formatErrorWithSource,
    formatDebugContextAlloc,
} from "./debug.cp";

// Compiler
export {
    TokenKind,
    Token,
    TokenStream,
} from "./compiler/tokens.cp";

export {
    LexerMode,
    Lexer,
    tokenize,
    tokenizeExpression,
} from "./compiler/lexer.cp";

export {
    NO_NODE,
    ExprId,
    StmtId,
    UnaryOpKind,
    BinOpKind,
    ExprKind,
    CallArg,
    ExprPair,
    NamedExpr,
    ExprNode,
    StmtKind,
    StmtNode,
    AstArena,
} from "./compiler/ast.cp";

export {
    Parser,
    parseTemplateSource,
    parseExpressionSource,
} from "./compiler/parser.cp";

export {
    UNPATCHED_JUMP,
    LOOP_FLAG_RECURSIVE,
    LOOP_FLAG_WITH_LOOP_VAR,
    InstructionKind,
    Instruction,
    MacroDef,
    BlockEntry,
    Instructions,
} from "./compiler/instructions.cp";

export {
    CodeGenerator,
    compileAstToInstructions,
    compileExprAstToInstructions,
} from "./compiler/codegen.cp";

export {
    UndeclaredVars,
    findUndeclaredInTemplate,
    findUndeclaredInExpr,
} from "./compiler/meta.cp";

// Built-in filters, tests, functions, and defaults
export {
    filterLower,
    filterUpper,
    filterTitle,
    filterCapitalize,
    filterTrim,
    filterReplace,
    filterSplit,
    filterLines,
    filterIndent,
    filterUrlencode,
    filterEscape,
    filterSafe,
    filterString,
    filterFormat,
    filterTruncate,
    filterCenter,
    filterStriptags,
} from "./filters_str.cp";

export {
    filterLength,
    filterReverse,
    filterFirst,
    filterLast,
    filterJoin,
    filterList,
    filterItems,
    filterSort,
    filterDictsort,
    filterUnique,
    filterAttr,
    lookupAttrPath,
    filterBatch,
    filterSlice,
    filterMin,
    filterMax,
    filterSum,
    filterChain,
    filterZip,
    filterGroupby,
    filterMapAttr,
    filterSelectTruthy,
} from "./filters_coll.cp";

export {
    CustomFilterFn,
    CustomFilterEntry,
    FilterRegistry,
    filterDefault,
    filterAbs,
    filterInt,
    filterFloat,
    filterRound,
    filterBool,
    filterPprint,
    filterTojson,
    filterFilesizeformat,
    filterMap,
    filterSelectOrReject,
    filterSelectOrRejectAttr,
    isBuiltinFilterName,
    applyBuiltinFilter,
} from "./filters_format.cp";

export {
    CustomTestFn,
    CustomTestEntry,
    TestRegistry,
    isBuiltinTestName,
    performBuiltinTest,
} from "./tests.cp";

export {
    CustomFunctionFn,
    CustomFunctionEntry,
    FunctionRegistry,
    isBuiltinFunctionName,
    fnRange,
    fnDict,
    fnNamespace,
    fnCycler,
    fnJoiner,
    fnLipsum,
    callBuiltinFunction,
} from "./functions.cp";

export {
    AutoEscapeCallback,
    defaultAutoEscapeCallback,
    noAutoEscapeCallback,
    alwaysHtmlAutoEscapeCallback,
    alwaysJsonAutoEscapeCallback,
    hasDefaultFilter,
    hasDefaultTest,
    hasDefaultFunction,
    DEFAULT_RECURSION_LIMIT,
} from "./defaults.cp";

// VM
export {
    FuelTracker,
    fuelForInstruction,
} from "./vm/vm_fuel.cp";

export {
    LocalBinding,
    Frame,
    Context,
} from "./vm/vm_context.cp";

export {
    LoopState,
    LoopStack,
} from "./vm/vm_loop.cp";

export {
    MacroObject,
    MacroStore,
} from "./vm/vm_macro.cp";

export {
    CompiledTemplateEntry,
    TemplateStore,
    BlockChain,
    BlockTable,
    State,
} from "./vm/vm_state.cp";

export {
    EvalStack,
    evalTemplateToString,
    evalExpressionToValue,
    evalInstructions,
} from "./vm/vm_eval.cp";

// High-level API
export {
    LoaderFn,
    safeJoinTemplatePath,
    MemoryTemplateEntry,
    MemoryLoader,
    PathLoader,
} from "./loader.cp";

export {
    CompiledExpression,
} from "./expression.cp";

export {
    Template,
    RenderOutputWithState,
    CompiledTemplate,
} from "./template.cp";

export {
    Environment,
} from "./environment.cp";

// Extended filters, formatting, tuples, compiler tools, analysis, sandbox, i18n, caching & batching
export {
    filterWordwrap,
    filterWordcount,
    filterXmlattr,
    filterPluralize,
    filterLstrip,
    filterRstrip,
    filterPadLeft,
    filterPadRight,
    filterEscapeJs,
    filterEscapeCsv,
    filterSlugify,
    filterFlatten,
    filterTake,
    filterSkip,
    filterEnumerate,
    filterPick,
    filterOmit,
    filterClamp,
    filterRadixFormat,
} from "./filters_extended.cp";

export {
    CivilDateTime,
    isLeapYear,
    valueToDateTime,
    filterDatetimeFormat,
    filterDateFormat,
    filterTimeFormat,
    formatRelativeSecondsAlloc,
} from "./filters_datetime.cp";

export {
    filterFloor,
    filterCeil,
    filterSqrt,
    filterMean,
    filterMedian,
    filterVariance,
    filterStddev,
    filterProduct,
    filterCumsum,
    filterPercentile,
    filterFormatPercent,
    filterFormatCurrency,
} from "./filters_math.cp";

export {
    ValuePair,
    ValueTriple,
    hashValue,
    deepMergeValues,
    resolveValuePath,
    DiffKind,
    ValueDiffEntry,
    diffValues,
} from "./value/value_tuple.cp";

export {
    FormatAlign,
    FormatSign,
    BraceFormatSpec,
    formatBraceAlloc,
    formatIntWithCommas,
    formatOrdinalAlloc,
    formatCompactNumberAlloc,
} from "./formatting_ext.cp";

export {
    InstructionStats,
    VerificationReport,
    verifyInstructions,
    OptimizationReport,
    optimizeInstructions,
} from "./compiler/optimizer.cp";

export {
    AstStats,
    formatAstTreeAlloc,
} from "./compiler/ast_printer.cp";

export {
    LintSeverity,
    LintDiagnostic,
    StringSet,
    TemplateAnalysis,
    analyzeTemplateSource,
    DepEdge,
    TemplateDepGraph,
} from "./template_analyzer.cp";

export {
    SyntaxPreset,
    migrateTemplateSyntax,
    normalizeTemplateWhitespace,
    TagCounts,
} from "./syntax_presets.cp";

export {
    AttributePolicy,
    ViolationKind,
    SandboxViolation,
    SandboxPolicy,
    SandboxReport,
    validateTemplateSafety,
} from "./sandbox.cp";

export {
    TraceEvent,
    SymbolCounter,
    VmProfiler,
} from "./vm/vm_profiler.cp";

export {
    ContextBuilder,
    SeqBuilder,
    KvPair,
    contextFromKvPairs,
    ContextOverlay,
} from "./context_builder.cp";

export {
    hashTemplateSource,
    CachedTemplateMeta,
    CacheStats,
    TemplateCache,
} from "./auto_reload.cp";

export {
    LineDiffOp,
    DiffLine,
    RenderedDiff,
    splitLinesBorrowed,
    diffRenderedOutputs,
    normalizeHtmlWhitespaceAlloc,
    htmlEquiv,
} from "./template_diff.cp";

export {
    PluralRule,
    TranslationEntry,
    LocaleCatalog,
    interpolateGettextAlloc,
    I18nRegistry,
} from "./i18n.cp";

export {
    BatchErrorPolicy,
    BatchItemResult,
    BatchRenderReport,
    renderBatch,
    renderBatchFromJson,
    loadTemplateBundleJson,
    exportTemplateBundleJson,
} from "./batch_renderer.cp";

export {
    SchemaFieldType,
    FieldSpec,
    SchemaViolation,
    SchemaValidationResult,
    TemplateSchema,
} from "./template_schema.cp";

export {
    ParamDoc,
    BlockDoc,
    TemplateDoc,
    extractTemplateDoc,
} from "./template_docs.cp";

export {
    unescapeJsonPointerToken,
    lookupJsonPointer,
    queryWildcard,
    findAllByKey,
    flattenMapValue,
    selectKeysByPrefix,
} from "./value/value_query.cp";

export {
    SourceMapEntry,
    SourceMap,
    formatTokenStreamAlloc,
} from "./compiler/source_map.cp";

import { Environment as Env } from "./environment.cp";
import { Value as Val } from "./value/value_core.cp";
import { Result as Res } from "./error.cp";

/// Convenience one-shot template rendering using a default `Environment`.
pub fn render(alloc: std.mem.Allocator, template_source: []const u8, ctx: Val): Res([]u8) {
    let env = Env.init(alloc);
    defer env.deinit();
    return env.renderStr(template_source, ctx);
}
