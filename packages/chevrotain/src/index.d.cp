// Type definitions for CP

export class IRange {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): IRange;
    fn isValid(): bool;
    fn length(): usize;
    fn contains(offset: usize): bool;
    fn containsRange(other: IRange): bool;
    fn strictlyContainsRange(other: IRange): bool;
    fn isContainedInRange(other: IRange): bool;
    fn isStrictlyContainedInRange(other: IRange): bool;
    fn overlaps(other: IRange): bool;
    fn equals(other: IRange): bool;
}

export fn isValidRange(r: IRange): bool;
export class PatternMatchResult {
    matched: bool,
    length: usize,
    payload: string,
    fn none(): PatternMatchResult;
    fn ok(length: usize): PatternMatchResult;
    fn withPayload(length: usize, payload: string): PatternMatchResult;
}

export enum PatternKind {
    NA,
    Literal,
    Regex,
    CharClass,
    Custom,
    CustomWithContext
}

export enum BuiltinCharClass {
    None,
    Whitespace,
    HorizontalWhitespace,
    LineBreak,
    Digits,
    Integer,
    Number,
    Identifier,
    Alpha,
    HexNumber,
    DoubleQuotedString,
    SingleQuotedString,
    LineCommentSlash,
    BlockCommentSlashStar
}

export class TokenPattern {
    kind: PatternKind,
    literal: string,
    regex_source: string,
    case_insensitive: bool,
    multiline: bool,
    char_class: BuiltinCharClass,
    custom_fn: CustomPatternMatcherFn?,
    custom_ctx_fn: CustomPatternMatcherWithContextFn?,
    fn na(): TokenPattern;
    fn fromLiteral(lit: string): TokenPattern;
    fn fromLiteralIgnoreCase(lit: string): TokenPattern;
    fn fromRegex(source: string): TokenPattern;
    fn fromRegexFlags(source: string, case_insensitive: bool, multiline: bool): TokenPattern;
    fn fromCharClass(cls: BuiltinCharClass): TokenPattern;
    fn fromCustom(f: CustomPatternMatcherFn): TokenPattern;
    fn fromCustomWithContext(f: CustomPatternMatcherWithContextFn): TokenPattern;
    fn isNA(): bool;
    fn isLiteral(): bool;
    fn isRegex(): bool;
    fn isCustom(): bool;
    fn describe(): string;
}

export enum TriBool {
    Unset,
    False,
    True
}

export class ITokenConfig {
    name: string,
    pattern: TokenPattern,
    label: string,
    group: string,
    categories: &[]u32,
    longer_alt: &[]u32,
    push_mode: string,
    pop_mode: bool,
    line_breaks: TriBool,
    start_chars_hint: &[]u8,
}

export class TokenType {
    name: string,
    tokenTypeIdx: u32,
    PATTERN: TokenPattern,
    LABEL: string,
    GROUP: string,
    PUSH_MODE: string,
    POP_MODE: bool,
    LINE_BREAKS: TriBool,
    categories_buf: [MAX_DIRECT_CATEGORIES]u32,
    categories_len: usize,
    category_matches_buf: [MAX_CATEGORY_MATCHES]u32,
    category_matches_len: usize,
    isParent: bool,
    longer_alt_buf: [MAX_LONGER_ALTS]u32,
    longer_alt_len: usize,
    start_chars_buf: [MAX_START_CHARS_HINT]u8,
    start_chars_len: usize,
    fn categories(): &[]u32;
    fn categoryMatches(): &[]u32;
    fn longerAlts(): &[]u32;
    fn startCharsHint(): &[]u8;
    fn matchesIdx(instance_idx: u32): bool;
    fn addCategory(_: auto, cat_idx: u32): bool;
    fn addCategoryMatch(_: auto, child_idx: u32): bool;
    fn addLongerAlt(_: auto, alt_idx: u32): bool;
    fn hasLabel(): bool;
    fn displayLabel(): string;
    fn isSkipped(): bool;
    fn hasCustomGroup(): bool;
}

export class IToken {
    image: string,
    startOffset: usize,
    endOffset: usize,
    startLine: usize,
    endLine: usize,
    startColumn: usize,
    endColumn: usize,
    tokenTypeIdx: u32,
    tokenTypeName: string,
    isInsertedInRecovery: bool,
    payload: string,
    fn isEOF(): bool;
    fn isValidLocation(): bool;
    fn range(): IRange;
}

export fn createEofToken(): IToken;
export fn createTokenInstance(tok_type: TokenType, image: string, start_offset: usize, end_offset: usize, start_line: usize, end_line: usize, start_column: usize, end_column: usize): IToken;
export fn tokenLabel(tok_type: TokenType): string;
export fn tokenName(tok_type: TokenType): string;
export fn hasTokenLabel(tok_type: TokenType): bool;
export fn isTokenType(tok_type: TokenType): bool;
export fn tokenMatcher(token: IToken, tok_type: TokenType): bool;
export fn tokenStructuredMatcher(tok_instance: IToken, tok_type: TokenType): bool;
export fn tokenStructuredMatcherNoCategories(token: IToken, tok_type: TokenType): bool;
export class TokenRegistry {
    allocator: std.mem.Allocator,
    tokens: std.ArrayListUnmanaged(TokenType),
    next_idx: u32,
    fn init(allocator: std.mem.Allocator): !TokenRegistry;
    fn deinit(_: auto);
    fn eof(): TokenType;
    fn createToken(_: auto, config: ITokenConfig): !TokenType;
    fn createLiteral(_: auto, name: string, lit: string): !TokenType;
    fn createRegex(_: auto, name: string, pattern: string): !TokenType;
    fn createCharClass(_: auto, name: string, cls: BuiltinCharClass): !TokenType;
    fn createCategory(_: auto, name: string): !TokenType;
    fn setLongerAlt(_: auto, tok_idx: u32, alt_idx: u32): bool;
    fn addCategoryToToken(_: auto, tok_idx: u32, parent_cat_idx: u32): bool;
    fn get(idx: u32): TokenType?;
    fn getByName(name: string): TokenType?;
    fn allTokens(): &[]TokenType;
    fn count(): usize;
    fn matches(token: IToken, target_idx: u32): bool;
    fn hasAnyCategories(): bool;
    fn augmentAllCategories(_: auto);
    fn propagateCategories(_: auto, path: &mut [64]u32, path_len: usize, curr_idx: u32);
}

export fn createEofTokenType(): TokenType;
export fn createToken(config: ITokenConfig): TokenType;
export fn augmentTokenTypes(token_types: &mut []TokenType);
export fn areTokenTypesIntersecting(a: TokenType, b: TokenType): bool;
export fn expandCategories(allocator: std.mem.Allocator, token_types: &[]TokenType): ![]u32;
export enum PositionTracking {
    full,
    onlyStart,
    onlyOffset
}

export enum LexerDefinitionErrorType {
    MISSING_PATTERN,
    INVALID_PATTERN,
    EOI_ANCHOR_FOUND,
    UNSUPPORTED_FLAGS_FOUND,
    DUPLICATE_PATTERNS_FOUND,
    INVALID_GROUP_TYPE_FOUND,
    PUSH_MODE_DOES_NOT_EXIST,
    MULTI_MODE_LEXER_WITHOUT_DEFAULT_MODE,
    MULTI_MODE_LEXER_WITHOUT_MODES_PROPERTY,
    MULTI_MODE_LEXER_DEFAULT_MODE_VALUE_DOES_NOT_EXIST,
    LEXER_DEFINITION_CANNOT_CONTAIN_UNDEFINED,
    SOI_ANCHOR_FOUND,
    EMPTY_MATCH_PATTERN,
    NO_LINE_BREAKS_FLAGS,
    UNREACHABLE_PATTERN,
    IDENTIFY_TERMINATOR,
    CUSTOM_LINE_BREAK,
    MISSING_LINE_TERMINATOR_OPTIMIZATION
}

export class ILexerDefinitionError {
    message: string,
    err_type: LexerDefinitionErrorType,
    token_type_name: string,
}

export class ILexingError {
    offset: usize,
    line: usize,
    column: usize,
    length: usize,
    message: string,
}

export class TokenGroupEntry {
    name: string,
    tokens: std.ArrayListUnmanaged(IToken),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ILexingResult {
    allocator: std.mem.Allocator,
    tokens: std.ArrayListUnmanaged(IToken),
    groups: std.ArrayListUnmanaged(TokenGroupEntry),
    errors: std.ArrayListUnmanaged(ILexingError),
    owned_messages: std.ArrayListUnmanaged(string),
    fn init(allocator: std.mem.Allocator): ILexingResult;
    fn deinit(_: auto);
    fn getGroup(group_name: string): &[]IToken;
    fn appendToGroup(_: auto, group_name: string, tok: IToken): !void;
}

export class DefaultLexerErrorProvider {
    fn buildUnexpectedCharactersMessage(allocator: std.mem.Allocator, full_text: string, start_offset: usize, length: usize, line: usize, column: usize): !string;
    fn buildUnableToPopLexerModeMessage(allocator: std.mem.Allocator, token: IToken): !string;
}

export class LexerModeDefinition {
    name: string,
    tokens: &[]TokenType,
}

export class MultiModeLexerDefinition {
    defaultMode: string,
    modes: &[]LexerModeDefinition,
}

export class ILexerConfig {
    positionTracking: PositionTracking,
    ensureOptimizations: bool,
    safeMode: bool,
    skipValidations: bool,
    recoveryEnabled: bool,
    traceInitPerf: bool,
}

export fn matchRegexAt(pattern: string, text: string, offset: usize, case_insensitive: bool): usize?;
export fn matchTokenPatternAt(pattern: TokenPattern, text: string, offset: usize, matched_tokens: &[]IToken): usize?;
export fn validateLexerDefinition(allocator: std.mem.Allocator, modes: &[]LexerModeDefinition, default_mode: string, is_multi_mode: bool): ![]ILexerDefinitionError;
export class Lexer {
    allocator: std.mem.Allocator,
    config: ILexerConfig,
    is_multi_mode: bool,
    default_mode_idx: usize,
    modes: std.ArrayListUnmanaged(CompiledLexerMode),
    lexerDefinitionErrors: std.ArrayListUnmanaged(ILexerDefinitionError),
    fn init(allocator: std.mem.Allocator, token_types: &[]TokenType, config: ILexerConfig): !Lexer;
    fn initMultiMode(allocator: std.mem.Allocator, def: MultiModeLexerDefinition, config: ILexerConfig): !Lexer;
    fn initInternal(allocator: std.mem.Allocator, mode_defs: &[]LexerModeDefinition, default_mode_name: string, is_multi_mode: bool, config: ILexerConfig): !Lexer;
    fn deinit(_: auto);
    fn findModeIndex(mode_name: string): usize?;
    fn tokenize(text: string): !ILexingResult;
    fn tokenizeWithMode(text: string, initial_mode: string): !ILexingResult;
}

export enum ProdKind {
    Rule,
    Terminal,
    NonTerminal,
    Alternation,
    Alternative,
    Option,
    Repetition,
    RepetitionMandatory,
    RepetitionWithSeparator,
    RepetitionMandatoryWithSeparator
}

export class Production {
    id: usize,
    kind: ProdKind,
    name: string,
    idx: usize,
    terminalType: TokenType,
    separator: TokenType,
    referencedRuleId: usize,
    maxLookahead: usize,
    ignoreAmbiguities: bool,
    hasPredicates: bool,
    definition: std.ArrayListUnmanaged(usize),
    orgText: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isOptional(): bool;
    fn isSequence(): bool;
    fn isBranching(): bool;
    fn dslName(): string;
}

export fn getProductionDslName(kind: ProdKind): string;
export fn getProductionTypeName(kind: ProdKind): string;
export fn isOptionalProd(prod: Production): bool;
export fn isSequenceProd(prod: Production): bool;
export fn isBranchingProd(prod: Production): bool;
export fn isTerminalProd(prod: Production): bool;
export fn isNonTerminalProd(prod: Production): bool;
export class Rule {
    id: usize,
    name: string,
    orgText: string,
}

export class Terminal {
    id: usize,
    terminalType: TokenType,
    idx: usize,
}

export class NonTerminal {
    id: usize,
    nonTerminalName: string,
    referencedRuleId: usize,
    idx: usize,
}

export class Alternation {
    id: usize,
    idx: usize,
    ignoreAmbiguities: bool,
    hasPredicates: bool,
    maxLookahead: usize,
}

export class Alternative {
    id: usize,
    name: string,
    ignoreAmbiguities: bool,
}

export class Option {
    id: usize,
    idx: usize,
    name: string,
    maxLookahead: usize,
}

export class Repetition {
    id: usize,
    idx: usize,
    name: string,
    maxLookahead: usize,
}

export class RepetitionMandatory {
    id: usize,
    idx: usize,
    name: string,
    maxLookahead: usize,
}

export class RepetitionWithSeparator {
    id: usize,
    idx: usize,
    separator: TokenType,
    name: string,
    maxLookahead: usize,
}

export class RepetitionMandatoryWithSeparator {
    id: usize,
    idx: usize,
    separator: TokenType,
    name: string,
    maxLookahead: usize,
}

export class GrammarResolveError {
    message: string,
    rule_name: string,
    missing_ref_name: string,
    prod_id: usize,
}

export class GrammarModel {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(Production),
    rules: std.ArrayListUnmanaged(usize),
    fn init(allocator: std.mem.Allocator): GrammarModel;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn allocNode(_: auto, prod: Production): !usize;
    fn get(id: usize): Production?;
    fn getPtr(_: auto, id: usize): (&mut Production)?;
    fn addChild(_: auto, parent_id: usize, child_id: usize): !void;
    fn setChildren(_: auto, parent_id: usize, children: &[]usize): !void;
    fn createRule(_: auto, name: string, children: &[]usize): !usize;
    fn createTerminal(_: auto, tok_type: TokenType, idx: usize): !usize;
    fn createNonTerminal(_: auto, rule_name: string, idx: usize): !usize;
    fn createAlternation(_: auto, alternatives: &[]usize, idx: usize, ignore_ambiguities: bool, has_predicates: bool, max_lookahead: usize): !usize;
    fn createAlternative(_: auto, children: &[]usize, name: string, ignore_ambiguities: bool): !usize;
    fn createOption(_: auto, children: &[]usize, idx: usize, name: string, max_lookahead: usize): !usize;
    fn createRepetition(_: auto, children: &[]usize, idx: usize, name: string, max_lookahead: usize): !usize;
    fn createRepetitionMandatory(_: auto, children: &[]usize, idx: usize, name: string, max_lookahead: usize): !usize;
    fn createRepetitionWithSeparator(_: auto, children: &[]usize, separator: TokenType, idx: usize, name: string, max_lookahead: usize): !usize;
    fn createRepetitionMandatoryWithSeparator(_: auto, children: &[]usize, separator: TokenType, idx: usize, name: string, max_lookahead: usize): !usize;
    fn findRuleByName(rule_name: string): usize?;
    fn ruleIds(): &[]usize;
}

export class GAstVisitor {
    ctx: *auto!?,
    onRule: GastVisitCallback?,
    onTerminal: GastVisitCallback?,
    onNonTerminal: GastVisitCallback?,
    onAlternation: GastVisitCallback?,
    onAlternative: GastVisitCallback?,
    onOption: GastVisitCallback?,
    onRepetition: GastVisitCallback?,
    onRepetitionMandatory: GastVisitCallback?,
    onRepetitionWithSeparator: GastVisitCallback?,
    onRepetitionMandatoryWithSeparator: GastVisitCallback?,
    fn visit(model: &GrammarModel, prod_id: usize);
    fn visitGrammar(model: &GrammarModel);
}

export fn resolveGrammar(allocator: std.mem.Allocator, model: &mut GrammarModel): ![]GrammarResolveError;
export fn assignOccurrenceIndices(model: &mut GrammarModel);
export fn getKeyForAutomaticLookahead(rule_idx: u32, method_type: u32, occurrence_idx: usize): u64;
export fn keyForTerminal(tok_idx: u32, occurrence_idx: usize): u64;
export fn keyForNonTerminal(rule_id: usize, occurrence_idx: usize): u64;
export fn keyForOption(occurrence_idx: usize): u64;
export fn keyForAlternation(occurrence_idx: usize): u64;
export fn keyForRepetition(occurrence_idx: usize): u64;
export fn keyForRepetitionMandatory(occurrence_idx: usize): u64;
export fn keyForRepetitionWithSeparator(occurrence_idx: usize): u64;
export fn keyForRepetitionMandatoryWithSeparator(occurrence_idx: usize): u64;
export class ISerializedGast {
    type_name: string,
    name: string,
    label: string,
    pattern: string,
    idx: usize,
    separator_name: string,
    separator_label: string,
    definition: std.ArrayListUnmanaged(ISerializedGast),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn serializeProduction(allocator: std.mem.Allocator, model: &GrammarModel, prod_id: usize): !ISerializedGast;
export fn serializeGrammar(allocator: std.mem.Allocator, model: &GrammarModel): !std.ArrayListUnmanaged(ISerializedGast);
export fn serializeGrammarToJson(allocator: std.mem.Allocator, grammar: &[]ISerializedGast): !string;
export fn appendUniqueTokenType(allocator: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(TokenType), tok: TokenType): !void;
export fn canMatchEmpty(model: &GrammarModel, prod_id: usize, depth: usize): bool;
export fn first(allocator: std.mem.Allocator, model: &GrammarModel, prod_id: usize): !std.ArrayListUnmanaged(TokenType);
export fn firstForSequence(allocator: std.mem.Allocator, model: &GrammarModel, seq: &[]usize): !std.ArrayListUnmanaged(TokenType);
export fn firstForBranching(allocator: std.mem.Allocator, model: &GrammarModel, branches: &[]usize): !std.ArrayListUnmanaged(TokenType);
export fn firstForTerminal(allocator: std.mem.Allocator, tok_type: TokenType): !std.ArrayListUnmanaged(TokenType);
export fn buildBetweenProdsFollowPrefix(allocator: std.mem.Allocator, inner_rule_name: string, occurrence_in_parent: usize): !string;
export fn buildInProdFollowPrefix(allocator: std.mem.Allocator, terminal_name: string, idx: usize): !string;
export fn nextSkipProd(seq: &[]usize, skip_idx: usize): &[]usize;
export class FollowEntry {
    key: string,
    tokens: std.ArrayListUnmanaged(TokenType),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FollowMap {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(FollowEntry),
    fn init(allocator: std.mem.Allocator): FollowMap;
    fn deinit(_: auto);
    fn put(_: auto, key_owned: string, tokens: &[]TokenType): !void;
    fn get(key: string): &[]TokenType;
    fn collectByPrefix(allocator: std.mem.Allocator, prefix: string): !std.ArrayListUnmanaged(TokenType);
}

export class RestWalker {
    ctx: *auto!?,
    onTerminal: RestWalkHook?,
    onNonTerminal: RestWalkHook?,
    fn walk(allocator: std.mem.Allocator, model: &GrammarModel, prod_id: usize, prev_rest: &[]usize): !void;
}

export fn computeAllProdsFollows(allocator: std.mem.Allocator, model: &GrammarModel): !FollowMap;
export fn buildTopProductionToFollows(allocator: std.mem.Allocator, model: &GrammarModel, all_follows: &FollowMap): !FollowMap;
export class TokenPath {
    tokens: std.ArrayListUnmanaged(TokenType),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !TokenPath;
    fn equals(other: &TokenPath): bool;
    fn intersects(other: &TokenPath): bool;
}

export class PathCollection {
    allocator: std.mem.Allocator,
    paths: std.ArrayListUnmanaged(TokenPath),
    fn init(allocator: std.mem.Allocator): PathCollection;
    fn deinit(_: auto);
    fn addUniqueSlice(_: auto, toks: &[]TokenType): !void;
}

export fn possiblePathsFrom(allocator: std.mem.Allocator, model: &GrammarModel, seq: &[]usize, max_length: usize): !PathCollection;
export fn nextPossibleTokensAfterProduction(allocator: std.mem.Allocator, model: &GrammarModel, top_rule_id: usize, target_prod_id: usize): !std.ArrayListUnmanaged(TokenType);
export enum ParserDefinitionErrorType {
    INVALID_RULE_NAME,
    DUPLICATE_RULE_NAME,
    INVALID_RULE_OVERRIDE,
    DUPLICATE_PRODUCTIONS,
    UNRESOLVED_SUBRULE_REF,
    LEFT_RECURSION,
    NONE_LAST_EMPTY_ALT,
    AMBIGUOUS_ALTS,
    AMBIGUOUS_PREFIX_ALTS,
    TOO_MANY_ALTS,
    NO_NON_EMPTY_LOOKAHEAD,
    EMPTY_ALT_WITH_NO_GATE,
    CONFLICT_TOKENS_RULES_NAMESPACE
}

export class IParserDefinitionError {
    message: string,
    err_type: ParserDefinitionErrorType,
    rule_name: string,
    occurrence: usize,
}

export class GrammarValidationResult {
    allocator: std.mem.Allocator,
    errors: std.ArrayListUnmanaged(IParserDefinitionError),
    owned_messages: std.ArrayListUnmanaged(string),
    fn init(allocator: std.mem.Allocator): GrammarValidationResult;
    fn deinit(_: auto);
    fn addError(_: auto, err_type: ParserDefinitionErrorType, rule_name: string, occurrence: usize, msg_owned: string): !void;
    fn isValid(): bool;
}

export fn validateRuleDoesNotAlreadyExist(allocator: std.mem.Allocator, rule_name: string, existing_names: &[]string, result: &mut GrammarValidationResult): !void;
export fn validateRuleIsOverridden(allocator: std.mem.Allocator, rule_name: string, existing_names: &[]string, result: &mut GrammarValidationResult): !void;
export fn identifyProductionForDuplicates(allocator: std.mem.Allocator, prod: Production): !string;
export fn validateNoDuplicateProductions(allocator: std.mem.Allocator, model: &GrammarModel, rule_id: usize, result: &mut GrammarValidationResult): !void;
export fn validateNoLeftRecursion(allocator: std.mem.Allocator, model: &GrammarModel, rule_id: usize, result: &mut GrammarValidationResult): !void;
export fn validateAlternationsInRule(allocator: std.mem.Allocator, model: &GrammarModel, prod_id: usize, rule_name: string, max_lookahead: usize, result: &mut GrammarValidationResult): !void;
export fn validateGrammar(allocator: std.mem.Allocator, model: &GrammarModel, max_lookahead: usize): !GrammarValidationResult;
export enum LookaheadProdType {
    Alternation,
    Option,
    Repetition,
    RepetitionMandatory,
    RepetitionWithSeparator,
    RepetitionMandatoryWithSeparator
}

export fn getProdType(kind: ProdKind): LookaheadProdType?;
export fn prodKindToMethodType(kind: ProdKind): u32;
export fn peekTokenLA(tokens: &[]IToken, curr_idx: usize, how_much: usize): IToken;
export fn lookaheadSequenceMatches(tokens: &[]IToken, curr_idx: usize, seq: &[]TokenType, use_categories: bool): bool;
export fn areAllOneTokenLookahead(paths: &[]TokenPath): bool;
export fn containsAnyCategory(paths: &[]TokenPath): bool;
export class SingleAlternativeLookahead {
    allocator: std.mem.Allocator,
    paths: PathCollection,
    is_single_token: bool,
    has_categories: bool,
    matches_empty: bool,
    single_tokens: std.ArrayListUnmanaged(TokenType),
    fn init(allocator: std.mem.Allocator, paths: PathCollection): !SingleAlternativeLookahead;
    fn deinit(_: auto);
    fn matches(tokens: &[]IToken, curr_idx: usize): bool;
    fn pathCount(): usize;
}

export class AlternationLookahead {
    allocator: std.mem.Allocator,
    alternatives: std.ArrayListUnmanaged(SingleAlternativeLookahead),
    empty_alt_idx: usize?,
    max_lookahead: usize,
    fn init(allocator: std.mem.Allocator, max_lookahead: usize): AlternationLookahead;
    fn deinit(_: auto);
    fn chooseAlternative(tokens: &[]IToken, curr_idx: usize): usize?;
    fn chooseAlternativeWithGates(tokens: &[]IToken, curr_idx: usize, gates: &[]bool): usize?;
}

export fn getLookaheadPathsForOptionalProd(allocator: std.mem.Allocator, model: &GrammarModel, prod_id: usize, max_lookahead: usize): !PathCollection;
export fn getLookaheadPathsForOr(allocator: std.mem.Allocator, model: &GrammarModel, alternation_id: usize, max_lookahead: usize): !std.ArrayListUnmanaged(PathCollection);
export fn getLookaheadPaths(allocator: std.mem.Allocator, model: &GrammarModel, rule_id: usize, prod_type: LookaheadProdType, occurrence: usize, max_lookahead: usize): !std.ArrayListUnmanaged(PathCollection);
export fn findProductionByKindAndIdx(model: &GrammarModel, root_id: usize, target_kind: ProdKind, target_idx: usize): usize;
export fn buildSingleAlternativeLookaheadFunction(allocator: std.mem.Allocator, paths: PathCollection): !SingleAlternativeLookahead;
export fn buildLookaheadFuncForOptionalProd(allocator: std.mem.Allocator, model: &GrammarModel, prod_id: usize, max_lookahead: usize): !SingleAlternativeLookahead;
export fn findMinimalDisambiguatingK(allocator: std.mem.Allocator, model: &GrammarModel, alternation_id: usize, max_lookahead: usize): !usize;
export fn buildLookaheadFuncForOr(allocator: std.mem.Allocator, model: &GrammarModel, alternation_id: usize, max_lookahead: usize): !AlternationLookahead;
export class LLkLookaheadStrategy {
    maxLookahead: usize,
    logging: bool,
    fn init(max_lookahead: usize): LLkLookaheadStrategy;
    fn buildLookaheadForAlternation(allocator: std.mem.Allocator, model: &GrammarModel, alternation_id: usize): !AlternationLookahead;
    fn buildLookaheadForOptional(allocator: std.mem.Allocator, model: &GrammarModel, prod_id: usize): !SingleAlternativeLookahead;
}

export class OptionalLookaheadEntry {
    key: u64,
    matcher: SingleAlternativeLookahead,
}

export class AlternationLookaheadEntry {
    key: u64,
    matcher: AlternationLookahead,
}

export class LookaheadCache {
    allocator: std.mem.Allocator,
    optionals: std.ArrayListUnmanaged(OptionalLookaheadEntry),
    alternations: std.ArrayListUnmanaged(AlternationLookaheadEntry),
    fn init(allocator: std.mem.Allocator): LookaheadCache;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn buildFromGrammar(_: auto, model: &GrammarModel, strategy: LLkLookaheadStrategy): !void;
    fn buildNodeRecursive(_: auto, model: &GrammarModel, prod_id: usize, rule_idx: u32, strategy: LLkLookaheadStrategy): !void;
    fn findOptionalIndex(key: u64): usize?;
    fn findAlternationIndex(key: u64): usize?;
    fn matchesOptional(key: u64, tokens: &[]IToken, curr_idx: usize): bool;
    fn chooseAlternation(key: u64, tokens: &[]IToken, curr_idx: usize): usize?;
    fn chooseAlternationWithGates(key: u64, tokens: &[]IToken, curr_idx: usize, gates: &[]bool): usize?;
}

export enum RecognitionExceptionKind {
    MismatchedToken,
    NoViableAlt,
    EarlyExit,
    NotAllInputParsed
}

export fn isRecognitionException(error_name: string): bool;
export class IRecognizerContext {
    ruleStack: std.ArrayListUnmanaged(string),
    ruleOccurrenceStack: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !IRecognizerContext;
    fn topRuleName(): string;
}

export class IRecognitionException {
    kind: RecognitionExceptionKind,
    name: string,
    message: string,
    token: IToken,
    previousToken: IToken,
    context: IRecognizerContext,
    resyncedTokens: std.ArrayListUnmanaged(IToken),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isMismatchedToken(): bool;
    fn isNoViableAlt(): bool;
    fn isEarlyExit(): bool;
    fn isNotAllInputParsed(): bool;
}

export class MismatchedTokenException {
    fn init(message: string, token: IToken, previous_token: IToken): IRecognitionException;
}

export class NoViableAltException {
    fn init(message: string, token: IToken, previous_token: IToken): IRecognitionException;
}

export class EarlyExitException {
    fn init(message: string, token: IToken, previous_token: IToken): IRecognitionException;
}

export class NotAllInputParsedException {
    fn init(message: string, token: IToken): IRecognitionException;
}

export class MismatchTokenMessageOpts {
    expected: TokenType,
    actual: IToken,
    previous: IToken,
    ruleName: string,
}

export class NoViableAltMessageOpts {
    expectedPathsPerAlt: &[]&[]TokenPath,
    actual: &[]IToken,
    previous: IToken,
    customUserDescription: string,
    ruleName: string,
}

export class EarlyExitMessageOpts {
    expectedIterationPaths: &[]TokenPath,
    actual: &[]IToken,
    previous: IToken,
    customUserDescription: string,
    ruleName: string,
}

export class NotAllInputParsedMessageOpts {
    firstRedundant: IToken,
    ruleName: string,
}

export fn truncateTokenImage(image: string, max_len: usize): string;
export fn formatTokenPath(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), path: &TokenPath): !void;
export fn formatExpectedPaths(allocator: std.mem.Allocator, paths: &[]TokenPath): !string;
export fn formatTokenLocation(allocator: std.mem.Allocator, tok: IToken): !string;
export class DefaultParserErrorProvider {
    fn buildMismatchTokenMessage(allocator: std.mem.Allocator, opts: MismatchTokenMessageOpts): !string;
    fn buildNoViableAltMessage(allocator: std.mem.Allocator, opts: NoViableAltMessageOpts): !string;
    fn buildEarlyExitMessage(allocator: std.mem.Allocator, opts: EarlyExitMessageOpts): !string;
    fn buildNotAllInputParsedMessage(allocator: std.mem.Allocator, opts: NotAllInputParsedMessageOpts): !string;
}

export class CstNodeLocation {
    startOffset: usize,
    endOffset: usize,
    startLine: usize,
    endLine: usize,
    startColumn: usize,
    endColumn: usize,
    fn empty(): CstNodeLocation;
    fn fromToken(tok: IToken): CstNodeLocation;
    fn isInitialized(): bool;
}

export fn setNodeLocationOnlyOffset(curr_loc: &mut CstNodeLocation, new_start_offset: usize, new_end_offset: usize);
export fn setNodeLocationFull(curr_loc: &mut CstNodeLocation, new_loc: CstNodeLocation);
export enum CstElementKind {
    Token,
    Node
}

export class CstElement {
    kind: CstElementKind,
    token: IToken,
    node_id: usize,
    fn fromToken(tok: IToken): CstElement;
    fn fromNodeId(id: usize): CstElement;
    fn isToken(): bool;
    fn isNode(): bool;
}

export class CstChildrenEntry {
    key: string,
    elements: std.ArrayListUnmanaged(CstElement),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CstChildrenDictionary {
    entries: std.ArrayListUnmanaged(CstChildrenEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addElement(_: auto, allocator: std.mem.Allocator, key: string, elem: CstElement): !void;
    fn has(key: string): bool;
    fn get(key: string): &[]CstElement;
    fn count(key: string): usize;
    fn firstToken(key: string): IToken?;
    fn firstNodeId(key: string): usize?;
    fn keyCount(): usize;
}

export class CstNode {
    id: usize,
    name: string,
    children: CstChildrenDictionary,
    recoveredNode: bool,
    location: CstNodeLocation,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn addTerminalToCst(allocator: std.mem.Allocator, node: &mut CstNode, token: IToken, token_type_name: string): !void;
export fn addNoneTerminalToCst(allocator: std.mem.Allocator, node: &mut CstNode, rule_name: string, child_node_id: usize): !void;
export fn addNonTerminalToCst(allocator: std.mem.Allocator, node: &mut CstNode, rule_name: string, child_node_id: usize): !void;
export class CstTree {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(CstNode),
    root_id: usize,
    fn init(allocator: std.mem.Allocator): CstTree;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn createNode(_: auto, rule_name: string): !usize;
    fn getNode(id: usize): CstNode?;
    fn nodeCount(): usize;
    fn addTerminal(_: auto, parent_id: usize, token: IToken, label: string, track_full_loc: bool, track_offset_loc: bool): !void;
    fn addChildNode(_: auto, parent_id: usize, child_id: usize, label: string, track_full_loc: bool, track_offset_loc: bool): !void;
    fn markRecovered(_: auto, node_id: usize);
    fn formatToString(allocator: std.mem.Allocator): !string;
    fn formatNodeRecursive(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), node_id: usize, depth: usize): !void;
}

export enum CstVisitResultKind {
    Void,
    Int,
    Float,
    Bool,
    String,
    Ptr
}

export class CstVisitValue {
    kind: CstVisitResultKind,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    str_val: string,
    ptr_val: *auto!?,
    fn none(): CstVisitValue;
    fn fromInt(v: i64): CstVisitValue;
    fn fromFloat(v: f64): CstVisitValue;
    fn fromBool(v: bool): CstVisitValue;
    fn fromString(v: string): CstVisitValue;
    fn fromPtr(p: *auto!?): CstVisitValue;
}

export class CstVisitorMethod {
    rule_name: string,
    handler: CstRuleVisitFn,
}

export class CstVisitorValidationError {
    message: string,
    rule_name: string,
    is_missing: bool,
}

export class BaseCstVisitor {
    allocator: std.mem.Allocator,
    grammar_rule_names: std.ArrayListUnmanaged(string),
    methods: std.ArrayListUnmanaged(CstVisitorMethod),
    with_defaults: bool,
    user_ctx: *auto!?,
    fn init(allocator: std.mem.Allocator, rule_names: &[]string): !BaseCstVisitor;
    fn initWithDefaults(allocator: std.mem.Allocator, rule_names: &[]string): !BaseCstVisitor;
    fn deinit(_: auto);
    fn registerHandler(_: auto, rule_name: string, handler: CstRuleVisitFn): !void;
    fn findHandler(rule_name: string): CstRuleVisitFn?;
    fn visit(tree: &CstTree, node_id: usize, param: *auto!?): CstVisitValue;
    fn visitChildrenDefault(tree: &CstTree, node: &CstNode, param: *auto!?): CstVisitValue;
    fn validateVisitor(allocator: std.mem.Allocator): ![]CstVisitorValidationError;
}

export class BaseCstVisitorWithDefaults {
    fn init(allocator: std.mem.Allocator, rule_names: &[]string): !BaseCstVisitor;
}

export fn validateVisitor(allocator: std.mem.Allocator, visitor: &BaseCstVisitor): ![]CstVisitorValidationError;
export fn generateCstDts(allocator: std.mem.Allocator, model: &GrammarModel): !string;
export enum NodeLocationTracking {
    none,
    onlyOffset,
    full
}

export class IParserConfig {
    recoveryEnabled: bool,
    maxLookahead: usize,
    skipValidations: bool,
    nodeLocationTracking: NodeLocationTracking,
    traceInitPerf: bool,
    dynamicTokensEnabled: bool,
}

export enum ActionValueKind {
    Empty,
    Int,
    Float,
    Bool,
    String,
    Token,
    CstNodeId,
    Ptr
}

export class ActionValue {
    kind: ActionValueKind,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    str_val: string,
    token_val: IToken,
    node_id: usize,
    ptr_val: *auto!?,
    fn empty(): ActionValue;
    fn fromInt(v: i64): ActionValue;
    fn fromFloat(v: f64): ActionValue;
    fn fromBool(v: bool): ActionValue;
    fn fromString(v: string): ActionValue;
    fn fromToken(t: IToken): ActionValue;
    fn fromNodeId(id: usize): ActionValue;
    fn fromPtr(p: *auto!?): ActionValue;
    fn isEmpty(): bool;
}

export fn EMPTY_ALT(val: ActionValue): ActionValue;
export class ConsumeMethodOpts {
    ERR_MSG: string,
    LABEL: string,
}

export class SubruleMethodOpts {
    LABEL: string,
    ARGS: *auto!?,
}

export class OptionMethodOpts {
    NAME: string,
    MAX_LOOKAHEAD: usize,
    has_gate: bool,
    gate_result: bool,
}

export class ManyMethodOpts {
    NAME: string,
    MAX_LOOKAHEAD: usize,
    has_gate: bool,
    gate_result: bool,
}

export class ManySepMethodOpts {
    SEP: TokenType,
    NAME: string,
    MAX_LOOKAHEAD: usize,
    has_gate: bool,
    gate_result: bool,
}

export class AtLeastOneMethodOpts {
    NAME: string,
    ERR_MSG: string,
    MAX_LOOKAHEAD: usize,
    has_gate: bool,
    gate_result: bool,
}

export class AtLeastOneSepMethodOpts {
    SEP: TokenType,
    NAME: string,
    ERR_MSG: string,
    MAX_LOOKAHEAD: usize,
    has_gate: bool,
    gate_result: bool,
}

export class OrMethodOpts {
    NAME: string,
    ERR_MSG: string,
    MAX_LOOKAHEAD: usize,
    IGNORE_AMBIGUITIES: bool,
}

export class LexerAdapterState {
    currIdx: usize,
    errorsLen: usize,
}

export class LexerAdapter {
    tokVector: &[]IToken,
    currIdx: usize,
    fn reset(_: auto);
    fn setInput(_: auto, tokens: &[]IToken);
    fn inputLen(): usize;
    fn isAtEndOfInput(): bool;
    fn LA(how_much: usize): IToken;
    fn consumeToken(_: auto): IToken;
    fn skipToken(_: auto): IToken;
    fn lastConsumedToken(): IToken;
    fn saveState(errors_len: usize): LexerAdapterState;
    fn restoreState(_: auto, state: LexerAdapterState);
}

export class PerfTraceEntry {
    phase: string,
    indent: usize,
}

export class PerfTracer {
    allocator: std.mem.Allocator,
    enabled: bool,
    indent: usize,
    entries: std.ArrayListUnmanaged(PerfTraceEntry),
    fn init(allocator: std.mem.Allocator, enabled: bool): PerfTracer;
    fn deinit(_: auto);
    fn beginPhase(_: auto, name: string): !void;
    fn endPhase(_: auto);
}

export class ParserRecorder {
    allocator: std.mem.Allocator,
    recordingPhase: bool,
    stack: std.ArrayListUnmanaged(usize),
    fn init(allocator: std.mem.Allocator): ParserRecorder;
    fn deinit(_: auto);
    fn beginRule(_: auto, model: &mut GrammarModel, rule_name: string): !usize;
    fn endRule(_: auto);
    fn currentParent(): usize;
    fn pushContainer(_: auto, model: &mut GrammarModel, prod_id: usize): !void;
    fn popContainer(_: auto);
    fn recordTerminal(_: auto, model: &mut GrammarModel, tok_type: TokenType, idx: usize): !void;
    fn recordNonTerminal(_: auto, model: &mut GrammarModel, rule_name: string, idx: usize): !void;
    fn beginOption(_: auto, model: &mut GrammarModel, idx: usize, opts: OptionMethodOpts): !void;
    fn beginMany(_: auto, model: &mut GrammarModel, idx: usize, opts: ManyMethodOpts): !void;
    fn beginManySep(_: auto, model: &mut GrammarModel, idx: usize, opts: ManySepMethodOpts): !void;
    fn beginAtLeastOne(_: auto, model: &mut GrammarModel, idx: usize, opts: AtLeastOneMethodOpts): !void;
    fn beginAtLeastOneSep(_: auto, model: &mut GrammarModel, idx: usize, opts: AtLeastOneSepMethodOpts): !void;
    fn beginAlternation(_: auto, model: &mut GrammarModel, idx: usize, opts: OrMethodOpts, has_predicates: bool): !void;
    fn beginAlternative(_: auto, model: &mut GrammarModel, name: string, ignore_ambiguities: bool): !void;
}

export class RecoveryContext {
    allocator: std.mem.Allocator,
    recoveryEnabled: bool,
    ruleStack: std.ArrayListUnmanaged(string),
    ruleOccurrenceStack: std.ArrayListUnmanaged(usize),
    backtrackDepth: usize,
    inRuleRecoveryMode: bool,
    reSyncFollows: FollowMap,
    fn init(allocator: std.mem.Allocator, recovery_enabled: bool): RecoveryContext;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn pushRule(_: auto, rule_name: string, occurrence: usize): !void;
    fn popRule(_: auto);
    fn currentRuleName(): string;
    fn isBackTracking(): bool;
    fn captureContext(allocator: std.mem.Allocator): !IRecognizerContext;
    fn canRecoverWithSingleTokenInsertion(expected_tok_type: TokenType, next_token: IToken, following_tokens: &[]TokenType): bool;
    fn canRecoverWithSingleTokenDeletion(expected_tok_type: TokenType, la2_token: IToken): bool;
    fn createVirtualInsertedToken(expected_tok_type: TokenType): IToken;
    fn collectCurrentRuleReSyncSet(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(TokenType);
    fn findReSyncTokenType(lexer: &LexerAdapter, resync_set: &[]TokenType): TokenType?;
    fn reSyncTo(allocator: std.mem.Allocator, lexer: &mut LexerAdapter, resync_tok_type: TokenType): !std.ArrayListUnmanaged(IToken);
}

export class OrAltDef {
    ALT: DslBlockFn,
    GATE: GatePredicateFn?,
    NAME: string,
    IGNORE_AMBIGUITIES: bool,
}

export class RegisteredRule {
    name: string,
    rule_idx: u32,
    impl_fn: RuleImplFn,
    gast_rule_id: usize,
}

export class ParserEngine {
    allocator: std.mem.Allocator,
    config: IParserConfig,
    outputCst: bool,
    user_ctx: *auto!?,
    tokensVocabulary: std.ArrayListUnmanaged(TokenType),
    hasCategories: bool,
    rules: std.ArrayListUnmanaged(RegisteredRule),
    grammar: GrammarModel,
    definitionErrors: GrammarValidationResult,
    lookaheadCache: LookaheadCache,
    lexerAdapter: LexerAdapter,
    recorder: ParserRecorder,
    recovery: RecoveryContext,
    perfTracer: PerfTracer,
    cst: CstTree,
    cstNodeStack: std.ArrayListUnmanaged(usize),
    activeRuleIdxStack: std.ArrayListUnmanaged(u32),
    errors: std.ArrayListUnmanaged(IRecognitionException),
    ownedErrorMessages: std.ArrayListUnmanaged(string),
    selfAnalysisPerformed: bool,
    fn init(allocator: std.mem.Allocator, token_vocabulary: &[]TokenType, config: IParserConfig, output_cst: bool): !ParserEngine;
    fn deinit(_: auto);
    fn setUserContext(_: auto, ctx: *auto!?);
    fn clearErrors(_: auto);
    fn reset(_: auto);
    fn setInput(_: auto, tokens: &[]IToken);
    fn input(_: auto, tokens: &[]IToken);
    fn isRecording(): bool;
    fn findRuleIndex(rule_name: string): usize?;
    fn RULE(_: auto, name: string, impl_fn: RuleImplFn): !void;
    fn OVERRIDE_RULE(_: auto, name: string, impl_fn: RuleImplFn): bool;
    fn performSelfAnalysis(_: auto): !void;
    fn getGAstProductions(_: auto): &GrammarModel;
    fn getSerializedGastProductions(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(ISerializedGast);
    fn getBaseCstVisitorConstructor(allocator: std.mem.Allocator): !BaseCstVisitor;
    fn getBaseCstVisitorConstructorWithDefaults(allocator: std.mem.Allocator): !BaseCstVisitor;
    fn parseRule(_: auto, rule_name: string): ActionValue;
    fn invokeRuleInternal(_: auto, rule_vec_idx: usize, occurrence: usize, cst_label: string): ActionValue;
    fn currentRuleIdx(): u32;
    fn LA(how_much: usize): IToken;
    fn SKIP_TOKEN(_: auto): IToken;
    fn GATE(cond: bool): bool;
    fn ACTION(_: auto, cb: DslBlockFn): ActionValue;
    fn BACKTRACK(_: auto, rule_name: string): bool;
    fn consumeInternal(_: auto, idx: usize, tok_type: TokenType, opts: ConsumeMethodOpts): IToken;
    fn attachTerminalToCurrentCst(_: auto, tok: IToken, tok_type: TokenType, custom_label: string);
    fn CONSUME(_: auto, tok_type: TokenType): IToken;
    fn CONSUME_OPTS(_: auto, tok_type: TokenType, opts: ConsumeMethodOpts): IToken;
    fn CONSUME1(_: auto, tok_type: TokenType): IToken;
    fn CONSUME2(_: auto, tok_type: TokenType): IToken;
    fn CONSUME3(_: auto, tok_type: TokenType): IToken;
    fn CONSUME4(_: auto, tok_type: TokenType): IToken;
    fn CONSUME5(_: auto, tok_type: TokenType): IToken;
    fn CONSUME6(_: auto, tok_type: TokenType): IToken;
    fn CONSUME7(_: auto, tok_type: TokenType): IToken;
    fn CONSUME8(_: auto, tok_type: TokenType): IToken;
    fn CONSUME9(_: auto, tok_type: TokenType): IToken;
    fn subruleInternal(_: auto, idx: usize, rule_name: string, opts: SubruleMethodOpts): ActionValue;
    fn SUBRULE(_: auto, rule_name: string): ActionValue;
    fn SUBRULE_OPTS(_: auto, rule_name: string, opts: SubruleMethodOpts): ActionValue;
    fn SUBRULE1(_: auto, rule_name: string): ActionValue;
    fn SUBRULE2(_: auto, rule_name: string): ActionValue;
    fn SUBRULE3(_: auto, rule_name: string): ActionValue;
    fn SUBRULE4(_: auto, rule_name: string): ActionValue;
    fn SUBRULE5(_: auto, rule_name: string): ActionValue;
    fn SUBRULE6(_: auto, rule_name: string): ActionValue;
    fn SUBRULE7(_: auto, rule_name: string): ActionValue;
    fn SUBRULE8(_: auto, rule_name: string): ActionValue;
    fn SUBRULE9(_: auto, rule_name: string): ActionValue;
    fn optionInternal(_: auto, idx: usize, def_fn: DslBlockFn, opts: OptionMethodOpts): ActionValue;
    fn OPTION(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION_OPTS(_: auto, def_fn: DslBlockFn, opts: OptionMethodOpts): ActionValue;
    fn OPTION1(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION2(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION3(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION4(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION5(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION6(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION7(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION8(_: auto, def_fn: DslBlockFn): ActionValue;
    fn OPTION9(_: auto, def_fn: DslBlockFn): ActionValue;
    fn orInternal(_: auto, idx: usize, alts: &[]OrAltDef, opts: OrMethodOpts): ActionValue;
    fn OR(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR_OPTS(_: auto, alts: &[]OrAltDef, opts: OrMethodOpts): ActionValue;
    fn OR1(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR2(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR3(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR4(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR5(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR6(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR7(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR8(_: auto, alts: &[]OrAltDef): ActionValue;
    fn OR9(_: auto, alts: &[]OrAltDef): ActionValue;
    fn manyInternal(_: auto, idx: usize, def_fn: DslBlockFn, opts: ManyMethodOpts);
    fn MANY(_: auto, def_fn: DslBlockFn);
    fn MANY_OPTS(_: auto, def_fn: DslBlockFn, opts: ManyMethodOpts);
    fn MANY1(_: auto, def_fn: DslBlockFn);
    fn MANY2(_: auto, def_fn: DslBlockFn);
    fn MANY3(_: auto, def_fn: DslBlockFn);
    fn MANY4(_: auto, def_fn: DslBlockFn);
    fn MANY5(_: auto, def_fn: DslBlockFn);
    fn MANY6(_: auto, def_fn: DslBlockFn);
    fn MANY7(_: auto, def_fn: DslBlockFn);
    fn MANY8(_: auto, def_fn: DslBlockFn);
    fn MANY9(_: auto, def_fn: DslBlockFn);
    fn manySepInternal(_: auto, idx: usize, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP1(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP2(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP3(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP4(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP5(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP6(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP7(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP8(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn MANY_SEP9(_: auto, opts: ManySepMethodOpts, def_fn: DslBlockFn);
    fn atLeastOneInternal(_: auto, idx: usize, def_fn: DslBlockFn, opts: AtLeastOneMethodOpts);
    fn AT_LEAST_ONE(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_OPTS(_: auto, def_fn: DslBlockFn, opts: AtLeastOneMethodOpts);
    fn AT_LEAST_ONE1(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE2(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE3(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE4(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE5(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE6(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE7(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE8(_: auto, def_fn: DslBlockFn);
    fn AT_LEAST_ONE9(_: auto, def_fn: DslBlockFn);
    fn atLeastOneSepInternal(_: auto, idx: usize, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP1(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP2(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP3(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP4(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP5(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP6(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP7(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP8(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
    fn AT_LEAST_ONE_SEP9(_: auto, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn);
}

export class CstParser {
    engine: ParserEngine,
    fn init(allocator: std.mem.Allocator, token_vocabulary: &[]TokenType, config: IParserConfig): !CstParser;
    fn deinit(_: auto);
    fn setUserContext(_: auto, ctx: *auto!?);
    fn RULE(_: auto, name: string, impl_fn: RuleImplFn): !void;
    fn OVERRIDE_RULE(_: auto, name: string, impl_fn: RuleImplFn): bool;
    fn performSelfAnalysis(_: auto): !void;
    fn setInput(_: auto, tokens: &[]IToken);
    fn input(_: auto, tokens: &[]IToken);
    fn reset(_: auto);
    fn parseRule(_: auto, rule_name: string): usize;
    fn errors(): &[]IRecognitionException;
    fn cst(_: auto): &CstTree;
    fn getGAstProductions(_: auto): &GrammarModel;
    fn getSerializedGastProductions(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(ISerializedGast);
    fn getBaseCstVisitorConstructor(allocator: std.mem.Allocator): !BaseCstVisitor;
    fn getBaseCstVisitorConstructorWithDefaults(allocator: std.mem.Allocator): !BaseCstVisitor;
}

export class EmbeddedActionsParser {
    engine: ParserEngine,
    fn init(allocator: std.mem.Allocator, token_vocabulary: &[]TokenType, config: IParserConfig): !EmbeddedActionsParser;
    fn deinit(_: auto);
    fn setUserContext(_: auto, ctx: *auto!?);
    fn RULE(_: auto, name: string, impl_fn: RuleImplFn): !void;
    fn OVERRIDE_RULE(_: auto, name: string, impl_fn: RuleImplFn): bool;
    fn performSelfAnalysis(_: auto): !void;
    fn setInput(_: auto, tokens: &[]IToken);
    fn input(_: auto, tokens: &[]IToken);
    fn reset(_: auto);
    fn parseRule(_: auto, rule_name: string): ActionValue;
    fn errors(): &[]IRecognitionException;
    fn getGAstProductions(_: auto): &GrammarModel;
    fn getSerializedGastProductions(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(ISerializedGast);
}

export class Parser {
    fn deprecationMessage(): string;
}

export class ISyntaxDiagramsOptions {
    resourceBase: string,
    css: string,
}

export fn createSyntaxDiagramsCode(allocator: std.mem.Allocator, grammar: &[]ISerializedGast, opts: ISyntaxDiagramsOptions): !string;
export class SvgBox {
    width: usize,
    height: usize,
    entry_y: usize,
}

export fn measureGastSvg(node: &ISerializedGast): SvgBox;
export fn renderProductionToSvg(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), node: &ISerializedGast, x: usize, y: usize): !void;
export fn renderRuleToSvg(allocator: std.mem.Allocator, rule: &ISerializedGast): !string;
export fn renderGrammarToSvg(allocator: std.mem.Allocator, grammar: &[]ISerializedGast): !string;
export fn renderProductionToEbnf(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), node: &ISerializedGast): !void;
export fn renderRuleToEbnf(allocator: std.mem.Allocator, rule: &ISerializedGast): !string;
export fn renderGrammarToEbnf(allocator: std.mem.Allocator, grammar: &[]ISerializedGast): !string;
export fn clearCache();
