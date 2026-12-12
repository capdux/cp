// Source: crates.io/lalrpop@0.23.2 (https://github.com/lalrpop/lalrpop, Apache-2.0 OR MIT) | Upstream LOC: 20393 -> CP LOC: 16371 (80.3%)
//
// Pure CP implementation of LALRPOP (LR(1)/LALR(1) & Lane-Table parser generator)
// ported from `crates.io/lalrpop@0.23.2` (excluding 40,220-line auto-generated `src/parser/lrgrammar.rs`):
// - `session.cp`:              Configuration, Session, FileText, Span, BitSet, StringBuf, Interner
// - `tok.cp`:                  Complete `.lalrpop` grammar file tokenizer (keywords, balanced actions, regexes)
// - `grammar_ast.cp`:          Parse Tree AST (`AstGrammar`) & compact indexed IR (`NormGrammar`)
// - `grammar_parser.cp`:       Hand-written recursive-descent parser for `.lalrpop` grammars
// - `lexer_dfa.cp`:            Regex -> Thompson NFA -> Subset DFA lexer generator & live runtime tokenizer
// - `lexer_advanced.cp`:       Character equivalence-class compression, DFA minimization, Rust lexer codegen
// - `lexer_regex_engine.cp`:   Thompson NFA simulator & product-automaton DFA-DFA token overlap detector
// - `lexer_unicode_tables.cp`: POSIX/bounded-repeat regex expander, DFA Boolean algebra, equivalence/subset/infiniteness
// - `lexer_scanner_ext.cp`:    StreamingLexer (line/col tracking), PeekableTokenStream, TokenStreamStats
// - `normalize_pass1.cp`:      Prevalidation, EBNF desugaring (*, +, ?, ()), macro expansion, lowering, lexer synthesis
// - `normalize_precedence.cp`: Precedence/associativity stratification & #[inline] dependency graph cycle detection
// - `normalize_tyinfer.cp`:    TypeRepr inference engine & grammar reachability/productivity health analyzer
// - `grammar_transforms.cp`:   Left/right recursion detector, LL(1) compatibility checker, BNF & FIRST/FOLLOW printers
// - `grammar_optimizer.cp`:    Duplicate production, common-prefix (left-factoring), unit-closure & usage analyzers
// - `ast_formatter.cp`:        Canonical `.lalrpop` AST pretty-printer & AST metrics
// - `lr1_first_follow.cp`:     FIRST/FOLLOW/NULLABLE fixpoint, LR(0)/LR(1) items, ACTION/GOTO, Conflicts
// - `lr1_build.cp`:            Canonical LR(1) & LALR(1) kernel-merging automaton builder
// - `lr1_lane_table.cp`:       LALRPOP Lane-Table conflict analysis & adaptive LR(1) escalation
// - `lr1_slr_lr0.cp`:          LR(0) & SLR(1) builders & LR(0) < SLR(1) < LALR(1) < LR(1) grammar classifier
// - `lr1_lookahead_k.cp`:      Pager (1977) weak & strong state compatibility predicates
// - `lr1_trace_error.cp`:      BFS shortest-path conflict tracer, conflict report & `.report` state dump
// - `lr1_trace_graph.cp`:      TraceGraph dual-branch visualizer, Tarjan SCC, AutomatonStats & DOT exporter
// - `lr1_error_recovery.cp`:   Minimal derivation table, caret counterexample synthesizer & panic-mode recovery
// - `lr1_table_compress.cp`:   Row deduplication, default-reduce extraction, Dragon Book CombTable compression
// - `lr1_codegen_table.cp`:    RustWrite & table-driven Rust parser code generator
// - `lr1_codegen_ascent.cp`:   Recursive-ascent codegen & live in-memory LR(1) parse-tree runtime (`runLrParser`)
// - `lr1_glr_earley.cp`:       Earley CFG recognizer (Aycock-Horspool) & `lalrpop_util::ParseError` formatter
// - `lr1_glr_runtime.cp`:      Generalized LR (GLR) multi-stack parser & Incremental checkpoint/rollback parser
// - `lr1_cyk_cnf.cp`:          Chomsky Normal Form (CNF) converter & CYK O(n^3) recognizer
// - `lr1_sppf_forest.cp`:      Shared Packed Parse Forest (SPPF) builder & ambiguous tree counter
// - `lr1_simulator_debug.cp`:  Step-by-step LR execution tracer & tabular debugger
// - `parse_tree_eval.cp`:      CST S-expr, pretty-tree, JSON, DOT, leaf reconstruction & derivation formatter
// - `action_codegen.cp`:       Pattern destructuring AST, free-variable analyzer & `__actionN` generator
// - `message_formatter.cp`:    Document layout combinators, ANSI styling & rustc-style snippet renderer
// - `codegen_cp_rust.cp`:      Compressed Rust codegen, native CP parser codegen & SHA-256 staleness check
// - `codegen_zig_ts.cp`:       CLI argument parser, native Zig parser codegen & JSON parse-table exporter
// - `codegen_templates.cp`:    Standard LALRPOP macro templates & multi-grammar batch compiler
// - `build_driver.cp`:         End-to-end `processGrammarSource` pipeline & `CompiledGrammar`
// - `lalrpop_presets.cp`:      Reference `.lalrpop` grammars (Calculator, JSON, S-Expr, Bool, LR1!=LALR1) & evaluators
// - `grammar_corpus_verify.cp`:Cross-validators (CombTable exactness, DFA minimization, LR/Earley/CYK triple check)
// - `lalrpop_lsp_tools.cp`:    IDE outline, go-to-definition, find-references, hover card & completions

export {
    LalrpopError,
    ColorConfig,
    CodegenMode,
    AlgorithmMode,
    Configuration,
    Span,
    LineCol,
    FileText,
    Severity,
    Diagnostic,
    Session,
    BitSet,
    strEq,
    strStartsWith,
    strHash,
    stripQuotes,
    StringBuf,
    Interner,
} from "./session.cp";

export {
    TokKind,
    Tok,
    TokErrorCode,
    TokError,
    isIdentStart,
    isIdentContinue,
    isWhitespace,
    isDigit,
    Tokenizer,
} from "./tok.cp";

export {
    Visibility,
    Associativity,
    Attribute,
    RepeatOp,
    SymbolKind,
    AstSymbol,
    ActionKind,
    AstAlternative,
    AstNonterminal,
    MatchRule,
    ExternTokenRule,
    AstGrammar,
    NormSymbolKind,
    NormSymbol,
    TerminalInfo,
    NonterminalInfo,
    Production,
    NormGrammar,
} from "./grammar_ast.cp";

export {
    GrammarParser,
    parseLalrpopGrammar,
} from "./grammar_parser.cp";

export {
    CharRange,
    NfaEdgeKind,
    NfaEdge,
    NfaState,
    Nfa,
    DfaState,
    LexedToken,
    LexerDfa,
} from "./lexer_dfa.cp";

export {
    CharClassMap,
    minimizeDfa,
    generateInternLexerCode,
} from "./lexer_advanced.cp";

export {
    NfaMatchResult,
    nfaLongestMatch,
    regexMatchesFull,
    OverlapResult,
    findDfaOverlap,
    checkRegexPairOverlap,
    extractLiteralPrefix,
} from "./lexer_regex_engine.cp";

export {
    expandPosixClasses,
    expandBoundedRepeats,
    expandRegexShorthands,
    completeDfa,
    complementDfa,
    ProductAcceptMode,
    productDfa,
    ShortestStringResult,
    findShortestAcceptedString,
    checkRegexEquivalence,
    checkRegexSubset,
    isDfaLanguageInfinite,
} from "./lexer_unicode_tables.cp";

export {
    PositionedToken,
    StreamingLexer,
    PeekableTokenStream,
    TokenStreamStats,
    computeTokenStreamStats,
} from "./lexer_scanner_ext.cp";

export {
    prevalidateGrammar,
    GrammarLowerer,
    buildLexerDfaForGrammar,
    normalizeGrammar,
} from "./normalize_pass1.cp";

export {
    PrecedenceSummary,
    analyzePrecedence,
    StratifiedRule,
    StratifiedGrammarPlan,
    stratifyNonterminal,
    InlineGraph,
    validatePrecedenceAndInline,
} from "./normalize_precedence.cp";

export {
    TypeReprKind,
    TypeRepr,
    TypeTable,
    GrammarHealthReport,
    analyzeGrammarHealth,
} from "./normalize_tyinfer.cp";

export {
    RecursionReport,
    analyzeRecursion,
    LL1CheckResult,
    checkLL1Compatibility,
    GrammarMetrics,
    computeGrammarMetrics,
    formatNormGrammarBnf,
    formatFirstFollowTable,
} from "./grammar_transforms.cp";

export {
    DuplicateProductionPair,
    findDuplicateProductions,
    productionsStructurallyEqual,
    CommonPrefixOpportunity,
    findCommonPrefixes,
    UnitClosureTable,
    SymbolUsageStats,
} from "./grammar_optimizer.cp";

export {
    formatAstGrammar,
    AstStats,
    computeAstStats,
} from "./ast_formatter.cp";

export {
    FirstSets,
    FollowSets,
    LR0Item,
    LR1Item,
    ActionKindLR,
    LRAction,
    ConflictKind,
    LRConflict,
    LRState,
    LRStateMachine,
} from "./lr1_first_follow.cp";

export {
    ItemSetBuilder,
    buildStateMachine,
} from "./lr1_build.cp";

export {
    LaneRow,
    LaneTable,
    PredecessorGraph,
    buildLaneTable,
    LaneTableBuildResult,
    buildWithLaneTable,
} from "./lr1_lane_table.cp";

export {
    GrammarClass,
    grammarClassName,
    GrammarClassReport,
    buildSlr1OrLr0StateMachine,
    classifyGrammar,
} from "./lr1_slr_lr0.cp";

export {
    statesHaveSameCore,
    areStatesWeaklyCompatible,
    areStatesReduceCompatible,
    PagerMergeReport,
    analyzePagerCompatibility,
} from "./lr1_lookahead_k.cp";

export {
    TraceStep,
    StateTrace,
    traceShortestPath,
    formatConflictReport,
    generateStateReport,
} from "./lr1_trace_error.cp";

export {
    TraceNodeKind,
    TraceNode,
    TraceGraph,
    AutomatonStats,
    SccResult,
    computeAutomatonSccs,
    computeAutomatonStats,
    exportAutomatonDot,
} from "./lr1_trace_graph.cp";

export {
    MinDerivationTable,
    ConflictExample,
    synthesizeConflictExample,
    RecoveredSyntaxError,
    RecoveryParseResult,
    runLrParserWithRecovery,
} from "./lr1_error_recovery.cp";

export {
    DeduplicatedTable,
    DefaultReduceTable,
    CombTable,
    expectedTokensForState,
} from "./lr1_table_compress.cp";

export {
    RustWrite,
    encodeActionInt,
    CompiledParseTables,
    generateTableDrivenCode,
} from "./lr1_codegen_table.cp";

export {
    generateRecursiveAscentCode,
    ParseNode,
    ParseTreeResult,
    runLrParser,
    lexAndParse,
} from "./lr1_codegen_ascent.cp";

export {
    ParseErrorKind,
    RuntimeParseError,
    buildSyntaxError,
    EarleyItem,
    earleyRecognize,
} from "./lr1_glr_earley.cp";

export {
    ParserCheckpoint,
    IncrementalLrParser,
    GlrParseResult,
    runGlrParser,
} from "./lr1_glr_runtime.cp";

export {
    CnfBinaryRule,
    CnfTerminalRule,
    CnfGrammar,
    convertToCnf,
    cykRecognize,
} from "./lr1_cyk_cnf.cp";

export {
    SppfNodeKind,
    SppfNode,
    SppfForest,
    buildCykSppfForest,
} from "./lr1_sppf_forest.cp";

export {
    TraceEventKind,
    LrTraceEvent,
    LrDebugTrace,
    runLrWithDebugTrace,
} from "./lr1_simulator_debug.cp";

export {
    ParseTreeMetrics,
    computeParseTreeMetrics,
    formatParseTreeSExpr,
    formatParseTreePretty,
    formatParseTreeJson,
    exportParseTreeDot,
    collectLeafTokens,
    formatDerivationSteps,
} from "./parse_tree_eval.cp";

export {
    PatternKind,
    PatternNode,
    PatternArena,
    FreeVariables,
    collectFreeVariables,
    generateActionFunctions,
} from "./action_codegen.cp";

export {
    AnsiStyle,
    ansiPrefix,
    ANSI_RESET,
    DocKind,
    DocNode,
    DocBuilder,
    renderDiagnosticSnippet,
} from "./message_formatter.cp";

export {
    isGeneratedOutputUpToDate,
    generateCompressedRustParser,
    generateCpParserCode,
} from "./codegen_cp_rust.cp";

export {
    CliOptions,
    parseCliArgs,
    LALRPOP_VERSION,
    LALRPOP_CLI_HELP,
    generateZigParserCode,
    exportParseTableJson,
} from "./codegen_zig_ts.cp";

export {
    MACRO_COMMA_TRAILING,
    MACRO_COMMA_NONEMPTY,
    MACRO_SEMI_LIST,
    MACRO_PAREN,
    MACRO_BRACKET,
    MACRO_BRACE,
    lookupBuiltinMacro,
    BatchGrammarInput,
    BatchItemSummary,
    BatchCompileReport,
    processGrammarBatch,
    isLalrpopFileName,
    defaultRustOutputPath,
    defaultCpOutputPath,
} from "./codegen_templates.cp";

export {
    CompiledGrammar,
    processGrammarSource,
} from "./build_driver.cp";

export {
    GRAMMAR_CALCULATOR,
    GRAMMAR_AMBIGUOUS_EXPR,
    GRAMMAR_SEXPR,
    GRAMMAR_JSON,
    GRAMMAR_BALANCED_PARENS,
    GRAMMAR_BOOL_LOGIC,
    GRAMMAR_LR1_NOT_LALR1,
    GRAMMAR_MACRO_COMMA,
    evalCalculatorParseTree,
    evalBoolLogicParseTree,
    PresetCompileSummary,
    compilePreset,
} from "./lalrpop_presets.cp";

export {
    verifyCompressedTablesExact,
    verifyMinimizedDfaEquivalence,
    TripleValidationResult,
    crossValidateLrEarleyCyk,
    verifyAstRoundtrip,
} from "./grammar_corpus_verify.cp";

export {
    OutlineKind,
    GrammarOutlineItem,
    extractGrammarOutline,
    findSymbolDefinition,
    findSymbolReferences,
    formatNonterminalHover,
    CompletionCandidate,
    suggestCompletions,
} from "./lalrpop_lsp_tools.cp";

export {
    OperatorPrecEntry,
    OperatorPrecedenceTable,
    ResolutionDecision,
    ConflictResolutionEntry,
    PrecedenceResolutionReport,
    resolveShiftReduceByPrecedence,
} from "./lr1_precedence_resolver.cp";

export {
    SplitMix64,
    GrammarSentenceGenerator,
    FuzzVerifyReport,
    fuzzVerifyStateMachine,
} from "./grammar_fuzz_gen.cp";

export {
    StateKernel,
    extractStateKernel,
    StateMachineDiff,
    compareStateMachines,
    countReduceOnlyStates,
    countShiftOnlyStates,
    actionTableDensityPercent,
    gotoTableDensityPercent,
    verifyStateMachineIntegrity,
} from "./lr1_canonical_split.cp";

export {
    LintRuleCode,
    LintFinding,
    GrammarLintReport,
    lintGrammarAndAutomaton,
} from "./grammar_diagnostics_ext.cp";

export {
    PARSE_TABLE_MAGIC,
    PARSE_TABLE_FORMAT_VERSION,
    encodeParseTables,
    decodeParseTables,
    parseTablesEqual,
    hashParseTables,
    verifyBinaryTableRoundtrip,
    formatBinaryTableStats,
    verifyTableBlobChecksum,
    TableFootprintEstimate,
    estimateTableFootprint,
} from "./lr1_canonical_tables.cp";

export {
    formatLr1Item,
    writeLr1ItemInto,
    formatLrStateDetailed,
    formatParseTableMarkdown,
    generateGrammarMarkdownDoc,
} from "./lr1_item_printer.cp";
