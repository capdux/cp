// Type definitions for CP

export error LalrpopError { LexError, ParseError, NormalizeError, RegexError, ConflictError, CodegenError, RuntimeParseError, InvalidConfig, OutOfMemory }

export enum ColorConfig {
    Yes,
    No,
    IfTty
}

export enum CodegenMode {
    TableDriven,
    RecursiveAscent
}

export enum AlgorithmMode {
    Lalr1,
    CanonicalLr1,
    LaneTable
}

export class Configuration {
    use_colors: ColorConfig,
    force_build: bool,
    emit_rerun_directives: bool,
    emit_comments: bool,
    emit_whitespace: bool,
    report_file: bool,
    unit_test_mode: bool,
    codegen_mode: CodegenMode,
    algorithm: AlgorithmMode,
    max_errors: usize,
    max_states: usize,
    fn init(): Configuration;
    fn setTableDriven(_: auto);
    fn setRecursiveAscent(_: auto);
    fn setAlgorithm(_: auto, mode: AlgorithmMode);
    fn setEmitComments(_: auto, v: bool);
    fn setEmitReport(_: auto, v: bool);
    fn setForceBuild(_: auto, v: bool);
}

export class Span {
    start: usize,
    end: usize,
    fn new(start: usize, end: usize): Span;
    fn empty(): Span;
    fn len(): usize;
    fn merge(other: Span): Span;
    fn eq(other: Span): bool;
}

export class LineCol {
    line: usize,
    col: usize,
}

export class FileText {
    path: &[]u8,
    text: &[]u8,
    newlines: []usize,
    fn init(alloc: std.mem.Allocator, path: &[]u8, text: &[]u8): FileText ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn lineCol(offset: usize): LineCol;
    fn lineSlice(offset: usize): &[]u8;
    fn spanText(span: Span): &[]u8;
}

export enum Severity {
    Error,
    Warning,
    Note,
    Help
}

export class Diagnostic {
    severity: Severity,
    span: Span,
    heading: &[]u8,
    detail: &[]u8,
}

export class Session {
    config: Configuration,
    diagnostics: []Diagnostic,
    diag_len: usize,
    diag_cap: usize,
    error_count: usize,
    warning_count: usize,
    fn init(alloc: std.mem.Allocator, config: Configuration): Session ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn addDiagnostic(_: auto, alloc: std.mem.Allocator, severity: Severity, span: Span, heading: &[]u8, detail: &[]u8): void ! LalrpopError;
    fn hasErrors(): bool;
    fn activeDiagnostics(): &[]Diagnostic;
}

export class BitSet {
    words: []u64,
    num_bits: usize,
    fn init(alloc: std.mem.Allocator, num_bits: usize): BitSet ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): BitSet ! LalrpopError;
    fn insert(_: auto, idx: usize): bool;
    fn remove(_: auto, idx: usize): bool;
    fn contains(idx: usize): bool;
    fn clear(_: auto);
    fn unionWith(_: auto, other: BitSet): bool;
    fn intersects(other: BitSet): bool;
    fn eq(other: BitSet): bool;
    fn count(): usize;
    fn isEmpty(): bool;
    fn hash(): u64;
}

export fn strEq(a: &[]u8, b: &[]u8): bool;
export fn strStartsWith(s: &[]u8, prefix: &[]u8): bool;
export fn strHash(s: &[]u8): u64;
export fn stripQuotes(s: &[]u8): &[]u8;
export class StringBuf {
    data: []u8,
    len: usize,
    cap: usize,
    fn init(alloc: std.mem.Allocator): StringBuf ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn ensureCapacity(_: auto, alloc: std.mem.Allocator, needed: usize): void ! LalrpopError;
    fn pushByte(_: auto, alloc: std.mem.Allocator, b: u8): void ! LalrpopError;
    fn pushStr(_: auto, alloc: std.mem.Allocator, s: &[]u8): void ! LalrpopError;
    fn pushUsize(_: auto, alloc: std.mem.Allocator, v: usize): void ! LalrpopError;
    fn pushI64(_: auto, alloc: std.mem.Allocator, v: i64): void ! LalrpopError;
    fn slice(): &[]u8;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export class Interner {
    items: [][]u8,
    len: usize,
    cap: usize,
    fn init(alloc: std.mem.Allocator): Interner ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn intern(_: auto, alloc: std.mem.Allocator, s: &[]u8): usize ! LalrpopError;
    fn get(id: usize): &[]u8;
}

export enum TokKind {
    KwGrammar,
    KwExtern,
    KwEnum,
    KwMatch,
    KwElse,
    KwPub,
    KwUse,
    KwType,
    KwMut,
    KwWhere,
    KwFor,
    KwIn,
    KwIf,
    KwAs,
    KwCrate,
    KwSuper,
    KwSelf,
    Id,
    MacroId,
    Lifetime,
    StringLiteral,
    RegexLiteral,
    IntegerLiteral,
    EqualsGreaterCode,
    EqualsGreaterQuestionCode,
    EqualsGreaterLookahead,
    EqualsGreaterLookbehind,
    Lookahead,
    Lookbehind,
    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    LAngle,
    RAngle,
    Comma,
    Colon,
    ColonColon,
    Semi,
    Equals,
    Arrow,
    FatArrow,
    FatArrowQuestion,
    Star,
    Plus,
    Question,
    Bang,
    Hash,
    Amp,
    Dot,
    DotDot,
    Underscore,
    At,
    Pipe,
    Eof
}

export class Tok {
    kind: TokKind,
    span: Span,
    text: &[]u8,
    fn isEof(): bool;
}

export enum TokErrorCode {
    UnrecognizedToken,
    UnterminatedStringLiteral,
    UnterminatedRegexLiteral,
    UnterminatedBlockComment,
    UnterminatedCodeBlock,
    UnterminatedAttribute,
    UnexpectedChar
}

export class TokError {
    location: usize,
    code: TokErrorCode,
}

export fn isIdentStart(c: u8): bool;
export fn isIdentContinue(c: u8): bool;
export fn isWhitespace(c: u8): bool;
export fn isDigit(c: u8): bool;
export class Tokenizer {
    text: &[]u8,
    pos: usize,
    last_error: TokError,
    has_error: bool,
    fn init(text: &[]u8): Tokenizer;
    fn peek(offset: usize): u8;
    fn eof(): bool;
    fn skipWhitespaceAndComments(_: auto): void ! LalrpopError;
    fn scanStringLiteral(_: auto): Tok ! LalrpopError;
    fn scanRegexLiteral(_: auto): Tok ! LalrpopError;
    fn scanBalancedActionCode(_: auto, start: usize, is_fallible: bool): Tok ! LalrpopError;
    fn classifyKeyword(word: &[]u8): TokKind;
    fn nextToken(_: auto): Tok ! LalrpopError;
    fn tokenizeAll(alloc: std.mem.Allocator, text: &[]u8): []Tok ! LalrpopError;
}

export enum Visibility {
    Private,
    Pub,
    PubCrate,
    PubSuper
}

export enum Associativity {
    None,
    Left,
    Right,
    All
}

export class Attribute {
    span: Span,
    name: &[]u8,
    arg_key: &[]u8,
    arg_val: &[]u8,
}

export enum RepeatOp {
    Star,
    Plus,
    Question
}

export enum SymbolKind {
    TerminalQuoted,
    TerminalRegex,
    Nonterminal,
    MacroCall,
    Repeat,
    Choose,
    Name,
    Lookahead,
    Lookbehind,
    ErrorRecovery
}

export class AstSymbol {
    span: Span,
    kind: SymbolKind,
    text: &[]u8,
    binding_name: &[]u8,
    repeat_op: RepeatOp,
    children: []usize,
}

export enum ActionKind {
    None,
    User,
    Fallible,
    Lookahead,
    Lookbehind
}

export class AstAlternative {
    span: Span,
    attrs: []Attribute,
    symbols: []usize,
    action_kind: ActionKind,
    action_code: &[]u8,
    precedence: i32,
    has_precedence: bool,
    assoc: Associativity,
}

export class AstNonterminal {
    span: Span,
    visibility: Visibility,
    name: &[]u8,
    args: []&[]u8,
    type_decl: &[]u8,
    is_inline: bool,
    alternatives: []AstAlternative,
}

export class MatchRule {
    span: Span,
    is_regex: bool,
    pattern: &[]u8,
    is_skip: bool,
    alias: &[]u8,
    priority: usize,
}

export class ExternTokenRule {
    span: Span,
    terminal_name: &[]u8,
    pattern_code: &[]u8,
}

export class AstGrammar {
    prefix: &[]u8,
    uses: []&[]u8,
    grammar_params: []&[]u8,
    match_rules: []MatchRule,
    extern_rules: []ExternTokenRule,
    extern_location_type: &[]u8,
    extern_error_type: &[]u8,
    nonterminals: []AstNonterminal,
    symbols: []AstSymbol,
    fn deinit(alloc: std.mem.Allocator);
    fn findNonterminal(name: &[]u8): usize?;
}

export enum NormSymbolKind {
    Terminal,
    Nonterminal
}

export class NormSymbol {
    kind: NormSymbolKind,
    id: usize,
    fn terminal(id: usize): NormSymbol;
    fn nonterminal(id: usize): NormSymbol;
    fn isTerminal(): bool;
    fn eq(other: NormSymbol): bool;
}

export class TerminalInfo {
    id: usize,
    name: &[]u8,
    pattern: &[]u8,
    is_regex: bool,
    is_eof: bool,
    is_error: bool,
    priority: usize,
}

export class NonterminalInfo {
    id: usize,
    name: &[]u8,
    type_name: &[]u8,
    is_public: bool,
    is_synthetic: bool,
    start_symbol_idx: usize?,
}

export class Production {
    id: usize,
    lhs: usize,
    rhs: []NormSymbol,
    action_id: usize,
    action_code: &[]u8,
    is_fallible: bool,
    span: Span,
    fn rhsLen(): usize;
}

export class NormGrammar {
    interner: Interner,
    terminals: []TerminalInfo,
    nonterminals: []NonterminalInfo,
    productions: []Production,
    eof_terminal: usize,
    augmented_start_nt: usize,
    public_start_nt: usize,
    start_production: usize,
    uses: []&[]u8,
    grammar_params: []&[]u8,
    match_rules: []MatchRule,
    fn deinit(alloc: std.mem.Allocator);
    fn numTerminals(): usize;
    fn numNonterminals(): usize;
    fn numProductions(): usize;
    fn terminalName(id: usize): &[]u8;
    fn nonterminalName(id: usize): &[]u8;
    fn symbolName(sym: NormSymbol): &[]u8;
    fn findTerminal(name: &[]u8): usize?;
    fn findNonterminal(name: &[]u8): usize?;
}

export class GrammarParser {
    tokens: &[]Tok,
    pos: usize,
    source: &[]u8,
    uses: []&[]u8,
    uses_len: usize,
    uses_cap: usize,
    params: []&[]u8,
    params_len: usize,
    params_cap: usize,
    match_rules: []MatchRule,
    match_len: usize,
    match_cap: usize,
    extern_rules: []ExternTokenRule,
    extern_len: usize,
    extern_cap: usize,
    extern_loc: &[]u8,
    extern_err: &[]u8,
    nts: []AstNonterminal,
    nts_len: usize,
    nts_cap: usize,
    syms: []AstSymbol,
    syms_len: usize,
    syms_cap: usize,
    fn init(alloc: std.mem.Allocator, source: &[]u8, tokens: &[]Tok): GrammarParser ! LalrpopError;
    fn peek(offset: usize): Tok;
    fn advance(_: auto): Tok;
    fn check(kind: TokKind): bool;
    fn matchKind(_: auto, kind: TokKind): bool;
    fn expectKind(_: auto, kind: TokKind): Tok ! LalrpopError;
    fn pushSymbol(_: auto, alloc: std.mem.Allocator, sym: AstSymbol): usize ! LalrpopError;
    fn pushUse(_: auto, alloc: std.mem.Allocator, s: &[]u8): void ! LalrpopError;
    fn pushParam(_: auto, alloc: std.mem.Allocator, s: &[]u8): void ! LalrpopError;
    fn pushMatchRule(_: auto, alloc: std.mem.Allocator, r: MatchRule): void ! LalrpopError;
    fn pushExternRule(_: auto, alloc: std.mem.Allocator, r: ExternTokenRule): void ! LalrpopError;
    fn pushNonterminal(_: auto, alloc: std.mem.Allocator, nt: AstNonterminal): void ! LalrpopError;
    fn parseUse(_: auto, alloc: std.mem.Allocator): void ! LalrpopError;
    fn parseGrammarHeader(_: auto, alloc: std.mem.Allocator): void ! LalrpopError;
    fn parseMatchBlock(_: auto, alloc: std.mem.Allocator): void ! LalrpopError;
    fn parseExternBlock(_: auto, alloc: std.mem.Allocator): void ! LalrpopError;
    fn parseAttributes(_: auto, alloc: std.mem.Allocator): []Attribute ! LalrpopError;
    fn parseSymbol(_: auto, alloc: std.mem.Allocator): usize ! LalrpopError;
    fn parseAtomSymbol(_: auto, alloc: std.mem.Allocator): usize ! LalrpopError;
    fn parseAlternative(_: auto, alloc: std.mem.Allocator): AstAlternative ! LalrpopError;
    fn parseNonterminal(_: auto, alloc: std.mem.Allocator): void ! LalrpopError;
    fn parseGrammar(_: auto, alloc: std.mem.Allocator): AstGrammar ! LalrpopError;
}

export fn parseLalrpopGrammar(alloc: std.mem.Allocator, source: &[]u8): AstGrammar ! LalrpopError;
export class CharRange {
    lo: u8,
    hi: u8,
    fn single(c: u8): CharRange;
    fn range(lo: u8, hi: u8): CharRange;
    fn matches(c: u8): bool;
}

export enum NfaEdgeKind {
    Epsilon,
    Range,
    NegatedRange
}

export class NfaEdge {
    kind: NfaEdgeKind,
    range: CharRange,
    target: usize,
}

export class NfaState {
    edges: []NfaEdge,
    edge_len: usize,
    edge_cap: usize,
    accept_token: usize?,
    accept_priority: usize,
    is_skip: bool,
}

export class Nfa {
    states: []NfaState,
    len: usize,
    cap: usize,
    start_state: usize,
    fn init(alloc: std.mem.Allocator): Nfa ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn newState(_: auto, alloc: std.mem.Allocator): usize ! LalrpopError;
    fn addEdge(_: auto, alloc: std.mem.Allocator, src_state: usize, edge: NfaEdge): void ! LalrpopError;
    fn addEpsilon(_: auto, alloc: std.mem.Allocator, src_state: usize, to: usize): void ! LalrpopError;
    fn addRange(_: auto, alloc: std.mem.Allocator, src_state: usize, lo: u8, hi: u8, to: usize): void ! LalrpopError;
    fn addLiteral(_: auto, alloc: std.mem.Allocator, lit: &[]u8, token_id: usize, priority: usize, is_skip: bool): void ! LalrpopError;
    fn addRegex(_: auto, alloc: std.mem.Allocator, pattern: &[]u8, token_id: usize, priority: usize, is_skip: bool): void ! LalrpopError;
}

export class DfaState {
    transitions: [128]i32,
    accept_token: usize?,
    accept_priority: usize,
    is_skip: bool,
}

export class LexedToken {
    token_id: usize,
    span: Span,
    text: &[]u8,
}

export class LexerDfa {
    states: []DfaState,
    fn fromNfa(alloc: std.mem.Allocator, nfa: &Nfa): LexerDfa ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn numStates(): usize;
    fn tokenize(alloc: std.mem.Allocator, input: &[]u8): []LexedToken ! LalrpopError;
}

export class CharClassMap {
    byte_to_class: [128]u8,
    num_classes: usize,
    fn build(dfa: &LexerDfa): CharClassMap;
    fn classOf(byte: u8): usize;
}

export fn minimizeDfa(alloc: std.mem.Allocator, dfa: &LexerDfa): LexerDfa ! LalrpopError;
export fn generateInternLexerCode(alloc: std.mem.Allocator, grammar: &NormGrammar, dfa: &LexerDfa): []u8 ! LalrpopError;
export class NfaMatchResult {
    matched: bool,
    match_len: usize,
    token_id: usize,
}

export fn nfaLongestMatch(alloc: std.mem.Allocator, nfa: &Nfa, input: &[]u8): NfaMatchResult ! LalrpopError;
export fn regexMatchesFull(alloc: std.mem.Allocator, pattern: &[]u8, input: &[]u8): bool ! LalrpopError;
export class OverlapResult {
    overlaps: bool,
    witness: []u8,
    fn deinit(alloc: std.mem.Allocator);
}

export fn findDfaOverlap(alloc: std.mem.Allocator, dfa1: &LexerDfa, dfa2: &LexerDfa): OverlapResult ! LalrpopError;
export fn checkRegexPairOverlap(alloc: std.mem.Allocator, pat1: &[]u8, pat2: &[]u8): OverlapResult ! LalrpopError;
export fn extractLiteralPrefix(pattern: &[]u8): &[]u8;
export fn expandPosixClasses(alloc: std.mem.Allocator, pattern: &[]u8): []u8 ! LalrpopError;
export fn expandBoundedRepeats(alloc: std.mem.Allocator, pattern: &[]u8): []u8 ! LalrpopError;
export fn expandRegexShorthands(alloc: std.mem.Allocator, pattern: &[]u8): []u8 ! LalrpopError;
export fn completeDfa(alloc: std.mem.Allocator, dfa: &LexerDfa): LexerDfa ! LalrpopError;
export fn complementDfa(alloc: std.mem.Allocator, dfa: &LexerDfa): LexerDfa ! LalrpopError;
export enum ProductAcceptMode {
    Intersection,
    Union,
    Difference,
    SymmetricDiff
}

export fn productDfa(alloc: std.mem.Allocator, dfa1: &LexerDfa, dfa2: &LexerDfa, mode: ProductAcceptMode): LexerDfa ! LalrpopError;
export class ShortestStringResult {
    found: bool,
    text: []u8,
    fn deinit(alloc: std.mem.Allocator);
}

export fn findShortestAcceptedString(alloc: std.mem.Allocator, dfa: &LexerDfa): ShortestStringResult ! LalrpopError;
export fn checkRegexEquivalence(alloc: std.mem.Allocator, pat1: &[]u8, pat2: &[]u8): bool ! LalrpopError;
export fn checkRegexSubset(alloc: std.mem.Allocator, pat1: &[]u8, pat2: &[]u8): bool ! LalrpopError;
export fn isDfaLanguageInfinite(alloc: std.mem.Allocator, dfa: &LexerDfa): bool ! LalrpopError;
export class PositionedToken {
    token: LexedToken,
    start_lc: LineCol,
    end_lc: LineCol,
}

export class StreamingLexer {
    dfa: &LexerDfa,
    input: &[]u8,
    pos: usize,
    line: usize,
    col: usize,
    tokens_emitted: usize,
    skipped_bytes: usize,
    fn init(dfa: &LexerDfa, input: &[]u8): StreamingLexer;
    fn advancePos(_: auto, new_pos: usize);
    fn next(_: auto): PositionedToken? ! LalrpopError;
    fn isAtEof(): bool;
}

export class PeekableTokenStream {
    tokens: &[]LexedToken,
    pos: usize,
    fn init(tokens: &[]LexedToken): PeekableTokenStream;
    fn peek(offset: usize): LexedToken?;
    fn next(_: auto): LexedToken?;
    fn remaining(): usize;
    fn rewind(_: auto, saved_pos: usize);
}

export class TokenStreamStats {
    total_tokens: usize,
    total_bytes: usize,
    longest_token_len: usize,
    shortest_token_len: usize,
    unique_token_ids: usize,
}

export fn computeTokenStreamStats(tokens: &[]LexedToken): TokenStreamStats;
export fn prevalidateGrammar(alloc: std.mem.Allocator, session: &mut Session, ast: &AstGrammar): void ! LalrpopError;
export class GrammarLowerer {
    interner: Interner,
    terms: []TerminalInfo,
    term_len: usize,
    term_cap: usize,
    nts: []NonterminalInfo,
    nt_len: usize,
    nt_cap: usize,
    prods: []Production,
    prod_len: usize,
    prod_cap: usize,
    synth_counter: usize,
    fn init(alloc: std.mem.Allocator): GrammarLowerer ! LalrpopError;
    fn ensureTerminal(_: auto, alloc: std.mem.Allocator, name: &[]u8, pattern: &[]u8, is_regex: bool, is_eof: bool, is_error: bool, priority: usize): usize ! LalrpopError;
    fn ensureNonterminal(_: auto, alloc: std.mem.Allocator, name: &[]u8, type_name: &[]u8, is_public: bool, is_synthetic: bool): usize ! LalrpopError;
    fn addProduction(_: auto, alloc: std.mem.Allocator, lhs: usize, rhs: &[]NormSymbol, action_code: &[]u8, is_fallible: bool, span: Span): usize ! LalrpopError;
    fn freshSynthName(_: auto, alloc: std.mem.Allocator, prefix: &[]u8): &[]u8 ! LalrpopError;
    fn lowerSymbol(_: auto, alloc: std.mem.Allocator, ast: &AstGrammar, sym_idx: usize): NormSymbol? ! LalrpopError;
    fn lower(_: auto, alloc: std.mem.Allocator, ast: &AstGrammar): NormGrammar ! LalrpopError;
}

export fn buildLexerDfaForGrammar(alloc: std.mem.Allocator, grammar: &NormGrammar): LexerDfa ! LalrpopError;
export fn normalizeGrammar(alloc: std.mem.Allocator, session: &mut Session, ast: &AstGrammar): NormGrammar ! LalrpopError;
export class PrecedenceSummary {
    nt_name: &[]u8,
    levels: []i32,
    has_precedence: bool,
    fn deinit(alloc: std.mem.Allocator);
    fn numLevels(): usize;
    fn tierIndex(level: i32): usize?;
}

export fn analyzePrecedence(alloc: std.mem.Allocator, session: &mut Session, nt: &AstNonterminal): PrecedenceSummary ! LalrpopError;
export class StratifiedRule {
    tier: usize,
    lhs_name: &[]u8,
    rhs_names: []&[]u8,
    rhs_is_terminal: []bool,
    action_code: &[]u8,
    fn deinit(alloc: std.mem.Allocator);
}

export class StratifiedGrammarPlan {
    interner: Interner,
    rules: []StratifiedRule,
    fn deinit(alloc: std.mem.Allocator);
    fn numRules(): usize;
}

export fn stratifyNonterminal(alloc: std.mem.Allocator, ast: &AstGrammar, nt: &AstNonterminal, summary: &PrecedenceSummary): StratifiedGrammarPlan ! LalrpopError;
export class InlineGraph {
    num_nodes: usize,
    adj: []bool,
    is_inline: []bool,
    fn build(alloc: std.mem.Allocator, ast: &AstGrammar): InlineGraph ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn hasInlineCycle(alloc: std.mem.Allocator): bool ! LalrpopError;
    fn dfsCycle(u: usize, color: []u8): bool;
    fn inlineOrder(alloc: std.mem.Allocator): []usize ! LalrpopError;
    fn dfsPostOrder(u: usize, visited: []bool, order: []usize, ord_len: &mut usize);
}

export fn validatePrecedenceAndInline(alloc: std.mem.Allocator, session: &mut Session, ast: &AstGrammar): void ! LalrpopError;
export enum TypeReprKind {
    Unit,
    SliceStr,
    Location,
    Named,
    Tuple,
    Option,
    Vec,
    ErrorRecovery
}

export class TypeRepr {
    kind: TypeReprKind,
    name: &[]u8,
    elem_indices: []usize,
    fn formatInto(alloc: std.mem.Allocator, sb: &mut StringBuf, arena: &[]TypeRepr): void ! LalrpopError;
}

export class TypeTable {
    arena: []TypeRepr,
    arena_len: usize,
    arena_cap: usize,
    terminal_types: []usize,
    nonterminal_types: []usize,
    fn infer(alloc: std.mem.Allocator, grammar: &NormGrammar): TypeTable ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn pushType(_: auto, alloc: std.mem.Allocator, kind: TypeReprKind, name: &[]u8, elems: &[]usize): usize ! LalrpopError;
    fn findFirstNonEmptyRhsType(grammar: &NormGrammar, nt_id: usize, default_ty: usize): usize;
    fn formatNonterminalType(alloc: std.mem.Allocator, nt_id: usize): []u8 ! LalrpopError;
}

export class GrammarHealthReport {
    unreachable_nts: []usize,
    unproductive_nts: []usize,
    duplicate_tokens: usize,
    fn deinit(alloc: std.mem.Allocator);
    fn isHealthy(): bool;
}

export fn analyzeGrammarHealth(alloc: std.mem.Allocator, grammar: &NormGrammar): GrammarHealthReport ! LalrpopError;
export class RecursionReport {
    direct_left_recursive: []bool,
    indirect_left_recursive: []bool,
    right_recursive: []bool,
    fn deinit(alloc: std.mem.Allocator);
    fn hasAnyLeftRecursion(): bool;
}

export fn analyzeRecursion(alloc: std.mem.Allocator, grammar: &NormGrammar, firsts: &FirstSets): RecursionReport ! LalrpopError;
export class LL1CheckResult {
    is_ll1: bool,
    conflict_count: usize,
}

export fn checkLL1Compatibility(alloc: std.mem.Allocator, grammar: &NormGrammar, firsts: &FirstSets, follows: &FollowSets): LL1CheckResult ! LalrpopError;
export class GrammarMetrics {
    num_terminals: usize,
    num_nonterminals: usize,
    num_productions: usize,
    num_epsilon_productions: usize,
    num_unit_productions: usize,
    max_rhs_len: usize,
    total_rhs_symbols: usize,
}

export fn computeGrammarMetrics(grammar: &NormGrammar): GrammarMetrics;
export fn formatNormGrammarBnf(alloc: std.mem.Allocator, grammar: &NormGrammar): []u8 ! LalrpopError;
export fn formatFirstFollowTable(alloc: std.mem.Allocator, grammar: &NormGrammar, firsts: &FirstSets, follows: &FollowSets): []u8 ! LalrpopError;
export class DuplicateProductionPair {
    prod_a: usize,
    prod_b: usize,
}

export fn findDuplicateProductions(alloc: std.mem.Allocator, grammar: &NormGrammar): []DuplicateProductionPair ! LalrpopError;
export fn productionsStructurallyEqual(a: Production, b: Production): bool;
export class CommonPrefixOpportunity {
    lhs: usize,
    prod_a: usize,
    prod_b: usize,
    prefix_len: usize,
}

export fn findCommonPrefixes(alloc: std.mem.Allocator, grammar: &NormGrammar): []CommonPrefixOpportunity ! LalrpopError;
export class UnitClosureTable {
    num_nonterminals: usize,
    derives: []bool,
    has_unit_cycle: bool,
    fn compute(alloc: std.mem.Allocator, grammar: &NormGrammar): UnitClosureTable ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn canUnitDerive(a: usize, b: usize): bool;
}

export class SymbolUsageStats {
    terminal_uses: []usize,
    nonterminal_uses: []usize,
    nonterminal_prods: []usize,
    fn compute(alloc: std.mem.Allocator, grammar: &NormGrammar): SymbolUsageStats ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn countUnusedTerminals(grammar: &NormGrammar): usize;
}

export fn formatAstGrammar(alloc: std.mem.Allocator, ast: &AstGrammar): []u8 ! LalrpopError;
export class AstStats {
    num_uses: usize,
    num_match_rules: usize,
    num_extern_rules: usize,
    num_nonterminals: usize,
    num_macros: usize,
    num_public_nts: usize,
    num_alternatives: usize,
    num_symbols: usize,
}

export fn computeAstStats(ast: &AstGrammar): AstStats;
export class FirstSets {
    num_terminals: usize,
    num_nonterminals: usize,
    first_nt: []BitSet,
    nullable_nt: []bool,
    fn compute(alloc: std.mem.Allocator, grammar: &NormGrammar): FirstSets ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn isNullable(nt: usize): bool;
    fn firstOfSequence(symbols: &[]NormSymbol, trailing: BitSet, out_set: &mut BitSet): bool;
    fn firstOfSequenceWithToken(symbols: &[]NormSymbol, lookahead_tid: usize, out_set: &mut BitSet): bool;
}

export class FollowSets {
    follow_nt: []BitSet,
    fn compute(alloc: std.mem.Allocator, grammar: &NormGrammar, firsts: &FirstSets): FollowSets ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
}

export class LR0Item {
    prod: usize,
    dot: usize,
    fn eq(other: LR0Item): bool;
    fn cmp(other: LR0Item): i8;
}

export class LR1Item {
    prod: usize,
    dot: usize,
    lookahead: BitSet,
    fn deinit(alloc: std.mem.Allocator);
    fn core(): LR0Item;
    fn canShift(grammar: &NormGrammar): bool;
    fn nextSymbol(grammar: &NormGrammar): NormSymbol?;
}

export enum ActionKindLR {
    Error,
    Shift,
    Reduce,
    Accept
}

export class LRAction {
    kind: ActionKindLR,
    target: usize,
    fn err(): LRAction;
    fn shift(state: usize): LRAction;
    fn reduce(prod: usize): LRAction;
    fn accept(): LRAction;
    fn isError(): bool;
    fn eq(other: LRAction): bool;
}

export enum ConflictKind {
    ShiftReduce,
    ReduceReduce
}

export class LRConflict {
    state: usize,
    lookahead: usize,
    kind: ConflictKind,
    action_a: usize,
    action_b: usize,
}

export class LRState {
    id: usize,
    items: []LR1Item,
    actions: []LRAction,
    gotos: []i32,
    fn deinit(alloc: std.mem.Allocator);
}

export class LRStateMachine {
    states: []LRState,
    conflicts: []LRConflict,
    num_terminals: usize,
    num_nonterminals: usize,
    eof_terminal: usize,
    start_production: usize,
    fn deinit(alloc: std.mem.Allocator);
    fn numStates(): usize;
    fn numConflicts(): usize;
    fn hasConflicts(): bool;
}

export class ItemSetBuilder {
    items: []LR1Item,
    len: usize,
    cap: usize,
    num_terminals: usize,
    fn init(alloc: std.mem.Allocator, num_terminals: usize): ItemSetBuilder ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn insertItem(_: auto, alloc: std.mem.Allocator, prod: usize, dot: usize, la: BitSet): bool ! LalrpopError;
    fn sortCanonical(_: auto);
    fn close(_: auto, alloc: std.mem.Allocator, grammar: &NormGrammar, firsts: &FirstSets): void ! LalrpopError;
    fn eqExact(other_items: &[]LR1Item): bool;
    fn eqCore(other_items: &[]LR1Item): bool;
    fn intoOwnedItems(_: auto, alloc: std.mem.Allocator): []LR1Item ! LalrpopError;
}

export fn buildStateMachine(alloc: std.mem.Allocator, grammar: &NormGrammar, mode: AlgorithmMode, max_states: usize): LRStateMachine ! LalrpopError;
export class LaneRow {
    origin_state: usize,
    lookahead_a: BitSet,
    lookahead_b: BitSet,
    fn deinit(alloc: std.mem.Allocator);
    fn isInconsistent(): bool;
}

export class LaneTable {
    conflict_state: usize,
    conflict: LRConflict,
    rows: []LaneRow,
    is_separable_in_lr1: bool,
    fn deinit(alloc: std.mem.Allocator);
    fn numOriginStates(): usize;
    fn formatTable(alloc: std.mem.Allocator, grammar: &NormGrammar): []u8 ! LalrpopError;
}

export class PredecessorGraph {
    num_states: usize,
    edges: []bool,
    fn build(alloc: std.mem.Allocator, sm: &LRStateMachine): PredecessorGraph ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn hasPredecessor(target: usize, pred: usize): bool;
    fn inDegree(target: usize): usize;
}

export fn buildLaneTable(alloc: std.mem.Allocator, sm: &LRStateMachine, conflict: LRConflict): LaneTable ! LalrpopError;
export class LaneTableBuildResult {
    machine: LRStateMachine,
    used_canonical_fallback: bool,
    lalr_conflicts: usize,
    final_conflicts: usize,
    fn deinit(alloc: std.mem.Allocator);
}

export fn buildWithLaneTable(alloc: std.mem.Allocator, grammar: &NormGrammar, max_states: usize): LaneTableBuildResult ! LalrpopError;
export enum GrammarClass {
    LR0,
    SLR1,
    LALR1,
    CanonicalLR1,
    NonLR1
}

export fn grammarClassName(cls: GrammarClass): &[]u8;
export class GrammarClassReport {
    class: GrammarClass,
    lr0_states: usize,
    lr0_conflicts: usize,
    slr1_conflicts: usize,
    lalr1_states: usize,
    lalr1_conflicts: usize,
    lr1_states: usize,
    lr1_conflicts: usize,
    fn formatSummary(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn buildSlr1OrLr0StateMachine(alloc: std.mem.Allocator, grammar: &NormGrammar, use_follow: bool, max_states: usize): LRStateMachine ! LalrpopError;
export fn classifyGrammar(alloc: std.mem.Allocator, grammar: &NormGrammar, max_states: usize): GrammarClassReport ! LalrpopError;
export fn statesHaveSameCore(a: &LRState, b: &LRState): bool;
export fn areStatesWeaklyCompatible(a: &LRState, b: &LRState): bool;
export fn areStatesReduceCompatible(grammar: &NormGrammar, a: &LRState, b: &LRState): bool;
export class PagerMergeReport {
    original_states: usize,
    same_core_pairs: usize,
    weakly_compatible_pairs: usize,
    incompatible_pairs: usize,
    estimated_merged_states: usize,
    fn formatSummary(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn analyzePagerCompatibility(alloc: std.mem.Allocator, sm: &LRStateMachine): PagerMergeReport ! LalrpopError;
export class TraceStep {
    from_state: usize,
    symbol: NormSymbol,
    to_state: usize,
}

export class StateTrace {
    steps: []TraceStep,
    fn deinit(alloc: std.mem.Allocator);
    fn formatPrefix(alloc: std.mem.Allocator, grammar: &NormGrammar): []u8 ! LalrpopError;
}

export fn traceShortestPath(alloc: std.mem.Allocator, sm: &LRStateMachine, target_state: usize): StateTrace ! LalrpopError;
export fn formatConflictReport(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): []u8 ! LalrpopError;
export fn generateStateReport(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): []u8 ! LalrpopError;
export enum TraceNodeKind {
    StateNode,
    ShiftEdge,
    ReduceEdge,
    RootNode
}

export class TraceNode {
    id: usize,
    kind: TraceNodeKind,
    state_id: usize,
    prod_id: usize,
    symbol: NormSymbol,
    parent: usize?,
}

export class TraceGraph {
    nodes: []TraceNode,
    len: usize,
    cap: usize,
    fn init(alloc: std.mem.Allocator): TraceGraph ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn addNode(_: auto, alloc: std.mem.Allocator, kind: TraceNodeKind, state_id: usize, prod_id: usize, sym: NormSymbol, parent: usize?): usize ! LalrpopError;
    fn buildForConflict(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, conflict: LRConflict): TraceGraph ! LalrpopError;
    fn formatTree(alloc: std.mem.Allocator, grammar: &NormGrammar): []u8 ! LalrpopError;
}

export class AutomatonStats {
    num_states: usize,
    num_shift_edges: usize,
    num_reduce_entries: usize,
    num_goto_edges: usize,
    num_accept_entries: usize,
    num_conflicts: usize,
    num_sccs: usize,
    max_scc_size: usize,
    num_reachable_states: usize,
    max_items_per_state: usize,
    total_items: usize,
}

export class SccResult {
    comp_id: []usize,
    num_components: usize,
    max_component_size: usize,
    fn deinit(alloc: std.mem.Allocator);
}

export fn computeAutomatonSccs(alloc: std.mem.Allocator, sm: &LRStateMachine): SccResult ! LalrpopError;
export fn computeAutomatonStats(alloc: std.mem.Allocator, sm: &LRStateMachine): AutomatonStats ! LalrpopError;
export fn exportAutomatonDot(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): []u8 ! LalrpopError;
export class MinDerivationTable {
    num_nonterminals: usize,
    derivations: [][]usize,
    has_derivation: []bool,
    fn compute(alloc: std.mem.Allocator, grammar: &NormGrammar): MinDerivationTable ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn expandSymbols(alloc: std.mem.Allocator, syms: &[]NormSymbol): []usize ! LalrpopError;
}

export class ConflictExample {
    conflict: LRConflict,
    prefix_tokens: []usize,
    lookahead_token: usize,
    rendered: []u8,
    fn deinit(alloc: std.mem.Allocator);
}

export fn synthesizeConflictExample(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, conflict: LRConflict): ConflictExample ! LalrpopError;
export class RecoveredSyntaxError {
    position: usize,
    unexpected_token_id: usize,
    state: usize,
    dropped_count: usize,
}

export class RecoveryParseResult {
    accepted: bool,
    reductions: usize,
    errors: []RecoveredSyntaxError,
    fn deinit(alloc: std.mem.Allocator);
    fn numErrors(): usize;
}

export fn runLrParserWithRecovery(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, tokens: &[]LexedToken, max_errors: usize): RecoveryParseResult ! LalrpopError;
export class DeduplicatedTable {
    num_rows: usize,
    row_width: usize,
    unique_rows: usize,
    row_index: []usize,
    data: []i64,
    fn compress(alloc: std.mem.Allocator, flat: &[]i64, num_rows: usize, row_width: usize): DeduplicatedTable ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn get(row: usize, col: usize): i64;
    fn retainedPercent(): usize;
}

export class DefaultReduceTable {
    num_states: usize,
    num_terminals: usize,
    default_action: []i64,
    overrides: []i64,
    fn build(alloc: std.mem.Allocator, tables: &CompiledParseTables): DefaultReduceTable ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn lookup(state: usize, terminal: usize): i64;
}

export class CombTable {
    num_rows: usize,
    row_width: usize,
    base: []i32,
    check: []i32,
    value: []i64,
    fn build(alloc: std.mem.Allocator, flat: &[]i64, num_rows: usize, row_width: usize): CombTable ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn lookup(row: usize, col: usize): i64;
    fn tableLen(): usize;
}

export fn expectedTokensForState(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, state: usize): []&[]u8 ! LalrpopError;
export class RustWrite {
    buf: StringBuf,
    indent_level: usize,
    fn init(alloc: std.mem.Allocator): RustWrite ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn indent(_: auto);
    fn dedent(_: auto);
    fn writeIndent(_: auto, alloc: std.mem.Allocator): void ! LalrpopError;
    fn writeln(_: auto, alloc: std.mem.Allocator, line: &[]u8): void ! LalrpopError;
    fn writeRaw(_: auto, alloc: std.mem.Allocator, text: &[]u8): void ! LalrpopError;
    fn writeUsize(_: auto, alloc: std.mem.Allocator, v: usize): void ! LalrpopError;
    fn writeI64(_: auto, alloc: std.mem.Allocator, v: i64): void ! LalrpopError;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn encodeActionInt(act: LRAction, start_prod: usize): i64;
export class CompiledParseTables {
    num_states: usize,
    num_terminals: usize,
    num_nonterminals: usize,
    action_table: []i64,
    eof_action_table: []i64,
    goto_table: []i64,
    fn build(alloc: std.mem.Allocator, sm: &LRStateMachine): CompiledParseTables ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
}

export fn generateTableDrivenCode(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, fingerprint: &[]u8): []u8 ! LalrpopError;
export fn generateRecursiveAscentCode(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, fingerprint: &[]u8): []u8 ! LalrpopError;
export class ParseNode {
    is_terminal: bool,
    symbol_id: usize,
    production_id: usize,
    text: &[]u8,
    span: Span,
    children: []usize,
}

export class ParseTreeResult {
    nodes: []ParseNode,
    root: usize,
    reductions: []usize,
    fn deinit(alloc: std.mem.Allocator);
    fn numNodes(): usize;
    fn numReductions(): usize;
}

export fn runLrParser(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, tokens: &[]LexedToken): ParseTreeResult ! LalrpopError;
export fn lexAndParse(alloc: std.mem.Allocator, grammar: &NormGrammar, dfa: &LexerDfa, sm: &LRStateMachine, input: &[]u8): ParseTreeResult ! LalrpopError;
export enum ParseErrorKind {
    InvalidToken,
    UnrecognizedEof,
    UnrecognizedToken,
    ExtraToken,
    User
}

export class RuntimeParseError {
    kind: ParseErrorKind,
    location: Span,
    found_token: &[]u8,
    expected: []&[]u8,
    user_message: &[]u8,
    fn deinit(alloc: std.mem.Allocator);
    fn formatMessage(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn buildSyntaxError(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, state: usize, tok_opt: LexedToken?): RuntimeParseError ! LalrpopError;
export class EarleyItem {
    prod: usize,
    dot: usize,
    origin: usize,
    fn eq(other: EarleyItem): bool;
}

export fn earleyRecognize(alloc: std.mem.Allocator, grammar: &NormGrammar, tokens: &[]LexedToken): bool ! LalrpopError;
export class ParserCheckpoint {
    sp: usize,
    tokens_consumed: usize,
    reductions: usize,
}

export class IncrementalLrParser {
    grammar: &NormGrammar,
    sm: &LRStateMachine,
    state_stack: []usize,
    sp: usize,
    tokens_consumed: usize,
    reductions: usize,
    accepted: bool,
    failed: bool,
    fn init(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): IncrementalLrParser ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn reset(_: auto);
    fn currentState(): usize;
    fn saveCheckpoint(): ParserCheckpoint;
    fn rollback(_: auto, cp: ParserCheckpoint);
    fn feedToken(_: auto, tid: usize): bool ! LalrpopError;
    fn finish(_: auto): bool ! LalrpopError;
}

export class GlrParseResult {
    accepted: bool,
    num_parses: usize,
    max_active_stacks: usize,
}

export fn runGlrParser(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, tokens: &[]LexedToken): GlrParseResult ! LalrpopError;
export class CnfBinaryRule {
    lhs: usize,
    left: usize,
    right: usize,
}

export class CnfTerminalRule {
    lhs: usize,
    terminal: usize,
}

export class CnfGrammar {
    num_nonterminals: usize,
    start_nt: usize,
    accepts_empty: bool,
    binary_rules: []CnfBinaryRule,
    terminal_rules: []CnfTerminalRule,
    fn deinit(alloc: std.mem.Allocator);
    fn numRules(): usize;
    fn formatSummary(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn convertToCnf(alloc: std.mem.Allocator, grammar: &NormGrammar): CnfGrammar ! LalrpopError;
export fn cykRecognize(alloc: std.mem.Allocator, cnf: &CnfGrammar, tokens: &[]LexedToken): bool ! LalrpopError;
export enum SppfNodeKind {
    TerminalLeaf,
    NonterminalSymbol,
    PackedDerivation
}

export class SppfNode {
    id: usize,
    kind: SppfNodeKind,
    symbol_id: usize,
    start_pos: usize,
    end_pos: usize,
    children: []usize,
}

export class SppfForest {
    nodes: []SppfNode,
    len: usize,
    cap: usize,
    root: usize?,
    fn init(alloc: std.mem.Allocator): SppfForest ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn addNode(_: auto, alloc: std.mem.Allocator, kind: SppfNodeKind, symbol_id: usize, start_pos: usize, end_pos: usize, children: &[]usize): usize ! LalrpopError;
    fn appendChild(_: auto, alloc: std.mem.Allocator, node_id: usize, child_id: usize): void ! LalrpopError;
    fn isAccepted(): bool;
    fn isAmbiguous(): bool;
    fn countTrees(alloc: std.mem.Allocator): u64 ! LalrpopError;
    fn countNode(id: usize, memo: []u64, computed: []bool): u64;
    fn formatSummary(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn buildCykSppfForest(alloc: std.mem.Allocator, cnf: &CnfGrammar, tokens: &[]LexedToken): SppfForest ! LalrpopError;
export enum TraceEventKind {
    Shift,
    Reduce,
    Goto,
    Accept,
    Error
}

export class LrTraceEvent {
    step: usize,
    kind: TraceEventKind,
    state: usize,
    lookahead_tid: usize,
    target: usize,
    stack_depth: usize,
}

export class LrDebugTrace {
    events: []LrTraceEvent,
    accepted: bool,
    max_stack_depth: usize,
    total_shifts: usize,
    total_reduces: usize,
    fn deinit(alloc: std.mem.Allocator);
    fn numEvents(): usize;
    fn formatTable(alloc: std.mem.Allocator, grammar: &NormGrammar): []u8 ! LalrpopError;
}

export fn runLrWithDebugTrace(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, tokens: &[]LexedToken): LrDebugTrace ! LalrpopError;
export class ParseTreeMetrics {
    total_nodes: usize,
    leaf_nodes: usize,
    internal_nodes: usize,
    max_depth: usize,
    num_reductions: usize,
}

export fn computeParseTreeMetrics(tree: &ParseTreeResult): ParseTreeMetrics;
export fn formatParseTreeSExpr(alloc: std.mem.Allocator, tree: &ParseTreeResult): []u8 ! LalrpopError;
export fn formatParseTreePretty(alloc: std.mem.Allocator, tree: &ParseTreeResult): []u8 ! LalrpopError;
export fn formatParseTreeJson(alloc: std.mem.Allocator, tree: &ParseTreeResult): []u8 ! LalrpopError;
export fn exportParseTreeDot(alloc: std.mem.Allocator, tree: &ParseTreeResult): []u8 ! LalrpopError;
export fn collectLeafTokens(alloc: std.mem.Allocator, tree: &ParseTreeResult): []u8 ! LalrpopError;
export fn formatDerivationSteps(alloc: std.mem.Allocator, grammar: &NormGrammar, tree: &ParseTreeResult): []u8 ! LalrpopError;
export enum PatternKind {
    Wildcard,
    Choose,
    Usize,
    CharLiteral,
    Path,
    Tuple,
    Struct
}

export class PatternNode {
    span: Span,
    kind: PatternKind,
    text: &[]u8,
    num_val: usize,
    children: []usize,
}

export class PatternArena {
    nodes: []PatternNode,
    len: usize,
    cap: usize,
    fn init(alloc: std.mem.Allocator): PatternArena ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, node: PatternNode): usize ! LalrpopError;
    fn wildcard(_: auto, alloc: std.mem.Allocator, span: Span): usize ! LalrpopError;
    fn choose(_: auto, alloc: std.mem.Allocator, span: Span, name: &[]u8): usize ! LalrpopError;
    fn tuple(_: auto, alloc: std.mem.Allocator, span: Span, elems: &[]usize): usize ! LalrpopError;
    fn enumVariant(_: auto, alloc: std.mem.Allocator, span: Span, path: &[]u8, args: &[]usize): usize ! LalrpopError;
    fn countCaptures(root: usize): usize;
    fn formatPattern(alloc: std.mem.Allocator, sb: &mut StringBuf, root: usize): void ! LalrpopError;
}

export class FreeVariables {
    lifetimes: []&[]u8,
    type_params: []&[]u8,
    fn deinit(alloc: std.mem.Allocator);
}

export fn collectFreeVariables(alloc: std.mem.Allocator, type_str: &[]u8): FreeVariables ! LalrpopError;
export fn generateActionFunctions(alloc: std.mem.Allocator, grammar: &NormGrammar, types: &TypeTable): []u8 ! LalrpopError;
export enum AnsiStyle {
    Plain,
    Bold,
    Red,
    Yellow,
    Cyan,
    Green,
    Dim
}

export fn ansiPrefix(style: AnsiStyle): &[]u8;
export enum DocKind {
    Text,
    Horiz,
    Vert,
    Indent,
    Wrap,
    Styled
}

export class DocNode {
    kind: DocKind,
    text: &[]u8,
    style: AnsiStyle,
    indent_cols: usize,
    wrap_width: usize,
    children: []usize,
}

export class DocBuilder {
    nodes: []DocNode,
    len: usize,
    cap: usize,
    fn init(alloc: std.mem.Allocator): DocBuilder ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn pushNode(_: auto, alloc: std.mem.Allocator, node: DocNode): usize ! LalrpopError;
    fn text(_: auto, alloc: std.mem.Allocator, s: &[]u8): usize ! LalrpopError;
    fn styled(_: auto, alloc: std.mem.Allocator, style: AnsiStyle, child: usize): usize ! LalrpopError;
    fn indent(_: auto, alloc: std.mem.Allocator, cols: usize, child: usize): usize ! LalrpopError;
    fn horiz(_: auto, alloc: std.mem.Allocator, children: &[]usize): usize ! LalrpopError;
    fn vert(_: auto, alloc: std.mem.Allocator, children: &[]usize): usize ! LalrpopError;
    fn wrap(_: auto, alloc: std.mem.Allocator, width: usize, text_str: &[]u8): usize ! LalrpopError;
    fn render(alloc: std.mem.Allocator, root: usize, use_color: bool): []u8 ! LalrpopError;
    fn renderNode(alloc: std.mem.Allocator, sb: &mut StringBuf, id: usize, cur_indent: usize, use_color: bool): void ! LalrpopError;
}

export fn renderDiagnosticSnippet(alloc: std.mem.Allocator, file: &FileText, diag: Diagnostic, use_color: bool): []u8 ! LalrpopError;
export fn isGeneratedOutputUpToDate(grammar_source: &[]u8, existing_output: &[]u8): bool;
export fn generateCompressedRustParser(alloc: std.mem.Allocator, grammar: &NormGrammar, dfa: &LexerDfa, sm: &LRStateMachine, fingerprint: &[]u8): []u8 ! LalrpopError;
export fn generateCpParserCode(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, fingerprint: &[]u8): []u8 ! LalrpopError;
export class CliOptions {
    config: Configuration,
    out_dir: &[]u8,
    show_help: bool,
    show_version: bool,
    input_files: []&[]u8,
    fn deinit(alloc: std.mem.Allocator);
}

export fn parseCliArgs(alloc: std.mem.Allocator, argv: &[]&[]u8): CliOptions ! LalrpopError;
export fn generateZigParserCode(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, fingerprint: &[]u8): []u8 ! LalrpopError;
export fn exportParseTableJson(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): []u8 ! LalrpopError;
export fn lookupBuiltinMacro(name: &[]u8): (&[]u8)?;
export class BatchGrammarInput {
    name: &[]u8,
    source: &[]u8,
}

export class BatchItemSummary {
    name: &[]u8,
    succeeded: bool,
    num_states: usize,
    num_conflicts: usize,
    code_bytes: usize,
}

export class BatchCompileReport {
    items: []BatchItemSummary,
    succeeded_count: usize,
    failed_count: usize,
    total_states: usize,
    total_conflicts: usize,
    fn deinit(alloc: std.mem.Allocator);
    fn formatReport(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn processGrammarBatch(alloc: std.mem.Allocator, config: Configuration, inputs: &[]BatchGrammarInput): BatchCompileReport ! LalrpopError;
export fn isLalrpopFileName(path: &[]u8): bool;
export fn defaultRustOutputPath(alloc: std.mem.Allocator, input_path: &[]u8): []u8 ! LalrpopError;
export fn defaultCpOutputPath(alloc: std.mem.Allocator, input_path: &[]u8): []u8 ! LalrpopError;
export class CompiledGrammar {
    grammar: NormGrammar,
    lexer: LexerDfa,
    state_machine: LRStateMachine,
    generated_code: []u8,
    report: []u8,
    conflict_report: []u8,
    fingerprint: []u8,
    fn deinit(alloc: std.mem.Allocator);
    fn numStates(): usize;
    fn numConflicts(): usize;
    fn hasConflicts(): bool;
    fn parseInput(alloc: std.mem.Allocator, input: &[]u8): ParseTreeResult ! LalrpopError;
}

export fn processGrammarSource(alloc: std.mem.Allocator, config: Configuration, source: &[]u8): CompiledGrammar ! LalrpopError;
export fn evalCalculatorParseTree(tree: &ParseTreeResult): i64 ! LalrpopError;
export fn evalBoolLogicParseTree(tree: &ParseTreeResult): bool ! LalrpopError;
export class PresetCompileSummary {
    name: &[]u8,
    num_states: usize,
    num_conflicts: usize,
    num_lexer_states: usize,
    code_bytes: usize,
}

export fn compilePreset(alloc: std.mem.Allocator, name: &[]u8, src: &[]u8, algo: AlgorithmMode): PresetCompileSummary ! LalrpopError;
export fn verifyCompressedTablesExact(alloc: std.mem.Allocator, sm: &LRStateMachine): bool ! LalrpopError;
export fn verifyMinimizedDfaEquivalence(alloc: std.mem.Allocator, dfa: &LexerDfa, input: &[]u8): bool ! LalrpopError;
export class TripleValidationResult {
    lr_accepted: bool,
    earley_accepted: bool,
    cyk_accepted: bool,
    all_agree: bool,
}

export fn crossValidateLrEarleyCyk(alloc: std.mem.Allocator, grammar: &NormGrammar, dfa: &LexerDfa, sm: &LRStateMachine, input: &[]u8): TripleValidationResult ! LalrpopError;
export fn verifyAstRoundtrip(alloc: std.mem.Allocator, source: &[]u8): bool ! LalrpopError;
export enum OutlineKind {
    Nonterminal,
    Macro,
    MatchBlock,
    ExternBlock
}

export class GrammarOutlineItem {
    name: &[]u8,
    kind: OutlineKind,
    span: Span,
    is_public: bool,
    num_alternatives: usize,
}

export fn extractGrammarOutline(alloc: std.mem.Allocator, ast: &AstGrammar): []GrammarOutlineItem ! LalrpopError;
export fn findSymbolDefinition(ast: &AstGrammar, name: &[]u8): Span?;
export fn findSymbolReferences(alloc: std.mem.Allocator, ast: &AstGrammar, name: &[]u8): []Span ! LalrpopError;
export fn formatNonterminalHover(alloc: std.mem.Allocator, grammar: &NormGrammar, firsts: &FirstSets, follows: &FollowSets, name: &[]u8): []u8 ! LalrpopError;
export class CompletionCandidate {
    label: &[]u8,
    detail: &[]u8,
}

export fn suggestCompletions(alloc: std.mem.Allocator, ast: &AstGrammar, prefix: &[]u8): []CompletionCandidate ! LalrpopError;
export class OperatorPrecEntry {
    terminal_name: &[]u8,
    precedence: i32,
    assoc: Associativity,
}

export class OperatorPrecedenceTable {
    entries: []OperatorPrecEntry,
    len: usize,
    cap: usize,
    fn init(alloc: std.mem.Allocator): OperatorPrecedenceTable ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, term_name: &[]u8, prec: i32, assoc: Associativity): void ! LalrpopError;
    fn lookup(term_name: &[]u8): OperatorPrecEntry?;
    fn productionPrecedence(grammar: &NormGrammar, prod_id: usize): OperatorPrecEntry?;
}

export enum ResolutionDecision {
    KeepShift,
    PreferReduce,
    MakeErrorNonAssoc,
    Unresolved
}

export class ConflictResolutionEntry {
    conflict: LRConflict,
    decision: ResolutionDecision,
}

export class PrecedenceResolutionReport {
    resolved_entries: []ConflictResolutionEntry,
    resolved_count: usize,
    unresolved_count: usize,
    fn deinit(alloc: std.mem.Allocator);
    fn formatReport(alloc: std.mem.Allocator, grammar: &NormGrammar): []u8 ! LalrpopError;
}

export fn resolveShiftReduceByPrecedence(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &mut LRStateMachine, table: &OperatorPrecedenceTable): PrecedenceResolutionReport ! LalrpopError;
export class SplitMix64 {
    state: u64,
    fn init(seed: u64): SplitMix64;
    fn nextU64(_: auto): u64;
    fn nextBound(_: auto, bound: usize): usize;
}

export class GrammarSentenceGenerator {
    grammar: &NormGrammar,
    min_derivs: MinDerivationTable,
    rng: SplitMix64,
    fn init(alloc: std.mem.Allocator, grammar: &NormGrammar, seed: u64): GrammarSentenceGenerator ! LalrpopError;
    fn deinit(alloc: std.mem.Allocator);
    fn generateSentence(_: auto, alloc: std.mem.Allocator, max_depth: usize): []LexedToken ! LalrpopError;
    fn expandNonterminal(_: auto, alloc: std.mem.Allocator, nt_id: usize, depth: usize, buf: &mut []LexedToken, len: &mut usize, cap: &mut usize): void ! LalrpopError;
    fn pushTok(_: auto, alloc: std.mem.Allocator, buf: &mut []LexedToken, len: &mut usize, cap: &mut usize, tid: usize): void ! LalrpopError;
}

export class FuzzVerifyReport {
    total_sentences: usize,
    accepted_sentences: usize,
    failed_sentences: usize,
    total_tokens_parsed: usize,
}

export fn fuzzVerifyStateMachine(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine, num_sentences: usize, max_depth: usize, seed: u64): FuzzVerifyReport ! LalrpopError;
export class StateKernel {
    state_id: usize,
    kernel_items: []LR0Item,
    fn deinit(alloc: std.mem.Allocator);
    fn len(): usize;
    fn eq(other: StateKernel): bool;
}

export fn extractStateKernel(alloc: std.mem.Allocator, state: &LRState, start_prod: usize): StateKernel ! LalrpopError;
export class StateMachineDiff {
    states_a: usize,
    states_b: usize,
    conflicts_a: usize,
    conflicts_b: usize,
    shift_edges_a: usize,
    shift_edges_b: usize,
    reduce_entries_a: usize,
    reduce_entries_b: usize,
    table_cells_a: usize,
    table_cells_b: usize,
    fn formatSummary(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn compareStateMachines(a: &LRStateMachine, b: &LRStateMachine): StateMachineDiff;
export fn countReduceOnlyStates(sm: &LRStateMachine): usize;
export fn countShiftOnlyStates(sm: &LRStateMachine): usize;
export fn actionTableDensityPercent(sm: &LRStateMachine): usize;
export fn gotoTableDensityPercent(sm: &LRStateMachine): usize;
export fn verifyStateMachineIntegrity(sm: &LRStateMachine): bool;
export enum LintRuleCode {
    UnreachableNonterminal,
    UnproductiveNonterminal,
    UnusedTerminal,
    DuplicateProduction,
    UnitProductionCycle,
    LRConflictDetected,
    InvalidAutomatonIntegrity,
    HighTableSparsity
}

export class LintFinding {
    code: LintRuleCode,
    severity: Severity,
    count: usize,
    summary: &[]u8,
}

export class GrammarLintReport {
    findings: []LintFinding,
    error_count: usize,
    warning_count: usize,
    info_count: usize,
    reduce_only_states: usize,
    action_density_pct: usize,
    fn deinit(alloc: std.mem.Allocator);
    fn isClean(): bool;
    fn formatReport(alloc: std.mem.Allocator): []u8 ! LalrpopError;
}

export fn lintGrammarAndAutomaton(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): GrammarLintReport ! LalrpopError;
export fn encodeParseTables(alloc: std.mem.Allocator, tables: &CompiledParseTables): []u8 ! LalrpopError;
export fn decodeParseTables(alloc: std.mem.Allocator, blob: &[]u8): CompiledParseTables ! LalrpopError;
export fn parseTablesEqual(a: &CompiledParseTables, b: &CompiledParseTables): bool;
export fn hashParseTables(alloc: std.mem.Allocator, tables: &CompiledParseTables): []u8 ! LalrpopError;
export fn verifyBinaryTableRoundtrip(alloc: std.mem.Allocator, sm: &LRStateMachine): bool ! LalrpopError;
export fn formatBinaryTableStats(alloc: std.mem.Allocator, sm: &LRStateMachine): []u8 ! LalrpopError;
export fn verifyTableBlobChecksum(blob: &[]u8, expected_sha256: &[]u8): bool;
export class TableFootprintEstimate {
    dense_action_bytes: usize,
    dense_goto_bytes: usize,
    total_dense_bytes: usize,
}

export fn estimateTableFootprint(sm: &LRStateMachine): TableFootprintEstimate;
export fn formatLr1Item(alloc: std.mem.Allocator, grammar: &NormGrammar, item: &LR1Item): []u8 ! LalrpopError;
export fn writeLr1ItemInto(alloc: std.mem.Allocator, sb: &mut StringBuf, grammar: &NormGrammar, item: &LR1Item): void ! LalrpopError;
export fn formatLrStateDetailed(alloc: std.mem.Allocator, grammar: &NormGrammar, state: &LRState): []u8 ! LalrpopError;
export fn formatParseTableMarkdown(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): []u8 ! LalrpopError;
export fn generateGrammarMarkdownDoc(alloc: std.mem.Allocator, grammar: &NormGrammar, sm: &LRStateMachine): []u8 ! LalrpopError;
