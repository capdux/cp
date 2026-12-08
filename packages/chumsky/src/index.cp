// Source: crates.io/chumsky@0.14.2 (https://codeberg.org/zesterer/chumsky, MIT) | Upstream LOC: 17318 -> CP LOC: 14327 (82.7%)
// Ergonomic, zero-copy parser combinator library in pure CP.

// --- Spans & Source Mapping (chumsky::span) ---
export {
    SpanOrder,
    SimpleSpan,
    simpleSpan,
    simpleSpanWithCtx,
    Span,
    SpanRange,
    Spanned,
    SpannedStr,
    withSpan,
    LineCol,
    LineColSpan,
    SourceMap,
    SpanContextRegistry,
} from "./span.cp";

// --- Either & Maybe Ownership Wrappers (chumsky::either, chumsky::util) ---
export {
    EitherSide,
    Either,
    MaybeRef,
    MaybeMut,
    CowStr,
} from "./either.cp";

// --- ParserExtra, Modes & ParseValue (chumsky::extra, chumsky::private) ---
export {
    ParseMode,
    ErrorDetail,
    ParserExtra,
    ParseValueKind,
    ParseEntry,
    TaggedValue,
    ParsePair,
    SpannedValue,
    ParseValue,
} from "./extra.cp";

// --- Error Types, Merging & ErrorBag (chumsky::error) ---
export {
    EmptyErr,
    Cheap,
    Simple,
    RichPattern,
    RichReasonKind,
    RichContext,
    RichReason,
    Rich,
    ErrorBag,
} from "./error.cp";

// --- Labelled Parsers & Context Propagation (chumsky::label) ---
export {
    DebugInfoOverride,
    LabelConfig,
    LabelFrame,
    LabelStack,
    LabelledSpec,
    LabelError,
} from "./label.cp";

// --- State Inspection & Rollback (chumsky::inspector) ---
export {
    InspectorEventKind,
    InspectorEvent,
    SimpleState,
    RollbackState,
    TruncateState,
    ParserState,
    StateCheckpoint,
} from "./inspector.cp";

// --- Grammar Debugging, EBNF & Runtime Trace (chumsky::debug) ---
export {
    DebugNodeKind,
    DebugNode,
    TraceEventKind,
    TraceEvent,
    DebugTrace,
} from "./debug.cp";

// --- Input Abstractions & InputRef (chumsky::input) ---
export {
    Cursor,
    Checkpoint,
    SpannedToken,
    InputKind,
    StrInput,
    SliceInput,
    SpannedInput,
    MappedSpan,
    WithContext,
    MappedInput,
    IoInput,
    Input,
    Emitter,
    MapExtra,
    InputRef,
} from "./input.cp";

// --- Token & Chunked Streams (chumsky::stream) ---
export {
    TokenKind,
    Token,
    Stream,
    IterStream,
    ChunkedStream,
} from "./stream.cp";

// --- Containers, Sequences & Repeat Bounds (chumsky::container) ---
export {
    RepeatBounds,
    ContainerKind,
    ContainerAccumulator,
    SeqKind,
    Seq,
    TypedContainer,
} from "./container.cp";

// --- Core Parser Engine, ParseResult & Packrat Memoization (chumsky) ---
export {
    ParseResult,
    OptParseValue,
    IndexRange,
    MapCallback,
    MapWithCallback,
    TryMapCallback,
    FilterCallback,
    ValidateCallback,
    FoldCallback,
    CustomCallback,
    SelectCallback,
    MapCtxCallback,
    StateCallback,
    PrattInfixCallback,
    PrattUnaryCallback,
    RecoverFallbackCallback,
    MemoKey,
    MemoEntry,
    MemoTable,
    PrattOpKind,
    PrattOpEntry,
    RecoveryKind,
    DelimPair,
    BinaryEndian,
    BinaryNumKind,
    ParserKind,
    ParserNode,
    Parser,
    ParserEngine,
    isDigitInRadix,
    isNonZeroDigitInRadix,
    matchRegexPrefix,
} from "./parser_core.cp";

// --- Primitives (chumsky::primitive) ---
export {
    End,
    Empty,
    JustCfg,
    Just,
    OneOfCfg,
    OneOf,
    NoneOf,
    Any,
    AnyRef,
    Todo,
    Custom,
    Select,
    Choice,
    Group,
    Set,
    MapCtx,
    SetState,
    endOfInput,
    empty,
    any,
    anyToken,
    anyRef,
    todo,
    just,
    justByte,
    justToken,
    oneOf,
    oneOfRange,
    oneOfSeq,
    noneOf,
    noneOfRange,
    custom,
    select,
    choice,
    group,
    set,
    mapCtx,
    setState,
} from "./primitive.cp";

// --- Mapping, Filtering, Slicing & Folding Combinators (chumsky::combinator) ---
export {
    Map,
    MapWith,
    TryMap,
    To,
    Ignored,
    Filter,
    Validate,
    ToSlice,
    SlicePair,
    SpannedComb,
    Foldl,
    Foldr,
    mapParseI64,
    mapParseU64,
    mapParseF64,
    tryMapParseI64,
    mapValueLen,
    mapNegateNum,
    mapPairToList,
    foldAddInt,
    foldSubInt,
    foldMulInt,
} from "./combinator_map.cp";

// --- Sequencing, Delimiting, Repetition & Lookahead Combinators (chumsky::combinator) ---
export {
    Then,
    ThenIgnore,
    IgnoreThen,
    DelimitedBy,
    PaddedBy,
    Repeated,
    SeparatedBy,
    Or,
    OrNot,
    AndIs,
    Not,
    Rewind,
    repeated,
    separatedBy,
} from "./combinator_seq.cp";

// --- Control, Boxing, Memoization & Caching Combinators (chumsky::combinator, chumsky::cache) ---
export {
    Boxed,
    Memoised,
    LabelledComb,
    WithCtx,
    DebugComb,
    ParserCache,
    boxed,
    memoised,
    labelled,
} from "./combinator_ctrl.cp";

// --- Iterator Parser Combinators (chumsky::IterParser) ---
export {
    IterStepKind,
    IterStep,
    IterParserConfig,
    IterParser,
    PartitionResult,
    iterParser,
} from "./combinator_iter.cp";

// --- Extended & Contextual Combinators ---
export {
    between,
    surroundedBy,
    optionalPrefix,
    optionalSuffix,
    separatedPair,
    keyValueList,
    delimitedList,
    parenList,
    bracketList,
    braceList,
    CountedParser,
    NestedInParser,
    BalancedSliceParser,
    takeUntilStr,
    splitDelimited,
    counted,
    nestedIn,
} from "./combinator_ext.cp";

// --- Error Recovery Strategies (chumsky::recovery) ---
export {
    RecoveryStrategy,
    ViaParser,
    SkipThenRetryUntil,
    SkipUntil,
    NestedDelimiters,
    RecoverWith,
    viaParser,
    skipThenRetryUntil,
    skipUntil,
    nestedDelimiters,
    defaultRecoveryFallback,
} from "./recovery.cp";

// --- Recursive Grammars (chumsky::recursive) ---
export {
    RecursiveMode,
    Recursive,
    RecursiveBuilderFn,
    recursive,
    recursiveDirect,
    recursiveIndirect,
    MutualRecursiveGroup,
} from "./recursive.cp";

// --- Pratt Operator-Precedence Parser (chumsky::pratt) ---
export {
    Associativity,
    assocLeft,
    assocRight,
    assocNone,
    OperatorResult,
    Infix,
    Prefix,
    Postfix,
    Operator,
    Pratt,
    infix,
    prefix,
    postfix,
    pratt,
    prattAddI64,
    prattSubI64,
    prattMulI64,
    prattDivI64,
    prattPowI64,
    prattNegI64,
    prattFactorialI64,
} from "./pratt.cp";

// --- Text & Indentation Parsers (chumsky::text) ---
export {
    TextExpected,
    Padded,
    CharClass,
    IndentConfig,
    whitespace,
    inlineWhitespace,
    newline,
    digits,
    digitsBounded,
    int,
    asciiIdent,
    unicodeIdent,
    ident,
    keyword,
    semanticIndentation,
    quotedString,
    lineComment,
    blockComment,
} from "./text.cp";

// --- Binary & Textual Number Parsers (chumsky::number) ---
export {
    ExpectedNumber,
    NumberParser,
    binaryNumber,
    beU8,
    beI8,
    beU16,
    beI16,
    beU32,
    beI32,
    beU64,
    beI64,
    beF32,
    beF64,
    leU8,
    leI8,
    leU16,
    leI16,
    leU32,
    leI32,
    leU64,
    leI64,
    leF32,
    leF64,
    signedInt,
    floatLiteral,
    hexLiteral,
} from "./number.cp";

// --- Regex Parser & Engine (chumsky::regex) ---
export {
    RegexMatch,
    RegexFlags,
    Regex,
    regex,
    RegexEngine,
} from "./regex.cp";

// --- Extension API v1 (chumsky::extension::v1) ---
export {
    ExtParseFn,
    ExtDescriptor,
    Ext,
    ExtensionRegistry,
    ext,
} from "./extension.cp";

// --- Lexer & Indentation Tokenizer ---
export {
    TOK_IDENT,
    TOK_INT,
    TOK_FLOAT,
    TOK_STRING,
    TOK_CHAR,
    TOK_KEYWORD,
    TOK_PUNCT,
    TOK_NEWLINE,
    TOK_INDENT,
    TOK_DEDENT,
    TOK_COMMENT,
    TOK_ERROR,
    KeywordDef,
    OperatorDef,
    LexerConfig,
    LexResult,
    Lexer,
} from "./lex.cp";

// --- Rich Diagnostic Renderer & Fuzzy Hints ---
export {
    DiagnosticSeverity,
    DiagnosticLabel,
    DiagnosticReport,
    RenderConfig,
    DiagnosticRenderer,
    editDistance,
    suggestClosest,
} from "./diagnostic.cp";

// --- ByteSet, KeywordTrie & Unicode Helpers ---
export {
    ByteSet,
    TrieMatch,
    TrieEntry,
    KeywordTrie,
    UnicodeRange,
    UnicodeCategory,
    classifyUnicode,
    countUtf8Codepoints,
    nthCodepointOffset,
} from "./combinator_match.cp";

// --- Static Grammar Analyzer & AST Arena ---
export {
    GrammarIssueKind,
    GrammarIssue,
    GrammarReport,
    GrammarAnalyzer,
    AstKind,
    AstNode,
    AstArena,
} from "./ast_builder.cp";

// --- LL(1) / PEG Prediction Tables (NULLABLE & FIRST sets) ---
export {
    NodePrediction,
    PredictionTable,
} from "./peg.cp";

// --- EBNF Grammar Compiler ---
export {
    EbnfExprKind,
    EbnfExpr,
    EbnfRule,
    EbnfGrammar,
} from "./ebnf.cp";

// --- Binary Cursor, TLV Framing & Indentation Blocks ---
export {
    BinaryCursor,
    TlvRecord,
    parseTlvStream,
    IndentBlock,
    parseIndentBlocks,
} from "./token_parser.cp";

// --- TokenTree (proc_macro), IncrementalParser (tokio), JSON & Calc Grammars ---
export {
    Delimiter,
    TokenTreeKind,
    TokenTree,
    TokenTreeResult,
    parseTokenTrees,
    FeedStatus,
    IncrementalParser,
    buildJsonParser,
    buildCalcParser,
} from "./grammar_expr.cp";

// --- S-Expr, CSV, INI & SemVer Parsers ---
export {
    buildSExprParser,
    CsvRow,
    CsvTable,
    parseCsv,
    IniEntry,
    IniDoc,
    parseIni,
    SemVer,
    parseSemVer,
} from "./grammar_formats.cp";

// --- Glob, URI, Duration & Boolean Logic Grammars ---
export {
    GlobTokenKind,
    GlobToken,
    GlobPattern,
    ParsedUri,
    parseUri,
    ParsedDuration,
    parseDuration,
    buildBoolExprParser,
} from "./query_grammar.cp";
