// Chevrotain Parser Engine: CstParser, EmbeddedActionsParser, full DSL (RULE, CONSUME1..9,
// SUBRULE1..9, OPTION1..9, OR1..9, MANY1..9, MANY_SEP1..9, AT_LEAST_ONE1..9, AT_LEAST_ONE_SEP1..9,
// BACKTRACK, ACTION, GATE), recording -> validation -> lookahead -> parsing, and error recovery.
import { strEq } from "cap:ascii";
import {
    TokenType,
    IToken,
    EOF,
    EOF_TOKEN_IDX,
    createEofToken,
    tokenMatcher,
    tokenStructuredMatcherNoCategories,
    tokenName,
} from "./tokens.cp";
import {
    INVALID_PROD_ID,
    ProdKind,
    GrammarModel,
    ISerializedGast,
    resolveGrammar,
    serializeGrammar,
    getKeyForAutomaticLookahead,
    METHOD_TYPE_OPTION,
    METHOD_TYPE_ALTERNATION,
    METHOD_TYPE_REPETITION,
    METHOD_TYPE_REPETITION_MANDATORY,
    METHOD_TYPE_REPETITION_WITH_SEP,
    METHOD_TYPE_REPETITION_MANDATORY_WITH_SEP,
} from "./gast.cp";
import {
    GrammarValidationResult,
    validateGrammar,
    computeAllProdsFollows,
    TokenPath,
} from "./grammar_analysis.cp";
import {
    LLkLookaheadStrategy,
    LookaheadCache,
} from "./lookahead.cp";
import {
    IRecognitionException,
    MismatchedTokenException,
    NoViableAltException,
    EarlyExitException,
    NotAllInputParsedException,
    DefaultParserErrorProvider,
    MismatchTokenMessageOpts,
    NoViableAltMessageOpts,
    EarlyExitMessageOpts,
    NotAllInputParsedMessageOpts,
} from "./errors.cp";
import {
    CstTree,
    BaseCstVisitor,
    INVALID_CST_NODE_ID,
} from "./cst.cp";
import {
    NodeLocationTracking,
    IParserConfig,
    DEFAULT_PARSER_CONFIG,
    ActionValue,
    ConsumeMethodOpts,
    SubruleMethodOpts,
    OptionMethodOpts,
    ManyMethodOpts,
    ManySepMethodOpts,
    AtLeastOneMethodOpts,
    AtLeastOneSepMethodOpts,
    OrMethodOpts,
    LexerAdapter,
    PerfTracer,
    ParserRecorder,
    RecoveryContext,
} from "./parser_core.cp";
const std = @import("std");

/// Callback function implementing a grammar rule body.
pub type RuleImplFn = fn (parser: *ParserEngine, user_ctx: *!?) ActionValue;

/// Callback function implementing an option/many/or alternative body.
pub type DslBlockFn = fn (parser: *ParserEngine, user_ctx: *!?) ActionValue;

/// Callback predicate function for gated alternatives / options.
pub type GatePredicateFn = fn (parser: *ParserEngine, user_ctx: *!?) bool;

/// Descriptor for a single alternative inside `OR` / `OR1..9`.
pub struct OrAltDef {
    ALT: DslBlockFn,
    GATE: GatePredicateFn? = null,
    NAME: string = "",
    IGNORE_AMBIGUITIES: bool = false,
}

/// Registered rule entry inside `ParserEngine`.
pub struct RegisteredRule {
    name: string = "",
    rule_idx: u32 = 0,
    impl_fn: RuleImplFn,
    gast_rule_id: usize = INVALID_PROD_ID,
}

/// Unified Chevrotain Parser Engine backing both `CstParser` (`outputCst = true`)
/// and `EmbeddedActionsParser` (`outputCst = false`).
pub struct ParserEngine {
    allocator: std.mem.Allocator,
    config: IParserConfig = DEFAULT_PARSER_CONFIG,
    outputCst: bool = true,
    user_ctx: *!? = null,

    /// Token vocabulary passed to the parser.
    tokensVocabulary: std.ArrayListUnmanaged(TokenType) = .empty,
    hasCategories: bool = false,

    /// Registered grammar rules.
    rules: std.ArrayListUnmanaged(RegisteredRule) = .empty,

    /// Grammar AST built during recording phase.
    grammar: GrammarModel,

    /// Validation results from `performSelfAnalysis`.
    definitionErrors: GrammarValidationResult,

    /// Precompiled LL(k) lookahead cache.
    lookaheadCache: LookaheadCache,

    /// Lexer token stream adapter.
    lexerAdapter: LexerAdapter = LexerAdapter{},

    /// GAST recording phase state.
    recorder: ParserRecorder,

    /// Recovery & call-stack state.
    recovery: RecoveryContext,

    /// Initialization performance tracer.
    perfTracer: PerfTracer,

    /// Concrete Syntax Tree built during `CstParser` parsing.
    cst: CstTree,
    cstNodeStack: std.ArrayListUnmanaged(usize) = .empty,

    /// Current active rule index (for lookahead cache key computation).
    activeRuleIdxStack: std.ArrayListUnmanaged(u32) = .empty,

    /// Recognition exceptions collected during the most recent parse.
    errors: std.ArrayListUnmanaged(IRecognitionException) = .empty,
    ownedErrorMessages: std.ArrayListUnmanaged(string) = .empty,

    /// True after `performSelfAnalysis()` has completed.
    selfAnalysisPerformed: bool = false,

    static fn init(
        allocator: std.mem.Allocator,
        token_vocabulary: []const TokenType,
        config: IParserConfig,
        output_cst: bool,
    ): ParserEngine! {
        let p = ParserEngine{
            allocator: allocator,
            config: config,
            outputCst: output_cst,
            user_ctx: null,
            tokensVocabulary: .empty,
            hasCategories: false,
            rules: .empty,
            grammar: GrammarModel.init(allocator),
            definitionErrors: GrammarValidationResult.init(allocator),
            lookaheadCache: LookaheadCache.init(allocator),
            lexerAdapter: LexerAdapter{},
            recorder: ParserRecorder.init(allocator),
            recovery: RecoveryContext.init(allocator, config.recoveryEnabled),
            perfTracer: PerfTracer.init(allocator, config.traceInitPerf),
            cst: CstTree.init(allocator),
            cstNodeStack: .empty,
            activeRuleIdxStack: .empty,
            errors: .empty,
            ownedErrorMessages: .empty,
            selfAnalysisPerformed: false,
        };

        for (tok of token_vocabulary) {
            try p.tokensVocabulary.append(allocator, tok);
            if (tok.isParent || tok.categories_len > 0) {
                p.hasCategories = true;
            }
        }
        return p;
    }

    fn deinit(*_) {
        _.tokensVocabulary.deinit(_.allocator);
        _.rules.deinit(_.allocator);
        _.grammar.deinit();
        _.definitionErrors.deinit();
        _.lookaheadCache.deinit();
        _.recorder.deinit();
        _.recovery.deinit();
        _.perfTracer.deinit();
        _.cst.deinit();
        _.cstNodeStack.deinit(_.allocator);
        _.activeRuleIdxStack.deinit(_.allocator);
        _.clearErrors();
        _.errors.deinit(_.allocator);
        _.ownedErrorMessages.deinit(_.allocator);
    }

    fn setUserContext(*_, ctx: *!?) {
        _.user_ctx = ctx;
    }

    fn clearErrors(*_) {
        for (*e of _.errors.items) {
            e.deinit(_.allocator);
        }
        _.errors.clearRetainingCapacity();
        for (m of _.ownedErrorMessages.items) {
            _.allocator.free(m);
        }
        _.ownedErrorMessages.clearRetainingCapacity();
    }

    /// Resets transient parse state (cursor, errors, CST, call stacks).
    fn reset(*_) {
        _.lexerAdapter.reset();
        _.recovery.reset();
        _.cst.clear();
        _.cstNodeStack.clearRetainingCapacity();
        _.activeRuleIdxStack.clearRetainingCapacity();
        _.clearErrors();
    }

    /// Sets the input token vector and resets parser state (mirrors `parser.input = tokens`).
    fn setInput(*_, tokens: []const IToken) {
        _.reset();
        _.lexerAdapter.setInput(tokens);
    }

    /// Alias for `setInput`.
    fn input(*_, tokens: []const IToken) {
        _.setInput(tokens);
    }

    /// Returns whether the parser is currently in the GAST recording phase.
    fn isRecording(): bool {
        return _.recorder.recordingPhase;
    }

    /// Looks up a registered rule index by name.
    fn findRuleIndex(rule_name: string): usize? {
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            if (strEq(_.rules.items[i].name, rule_name)) return i;
        }
        return null;
    }

    // ========================================================================
    // Rule Registration (`RULE` & `OVERRIDE_RULE`)
    // ========================================================================

    /// Registers a new grammar rule.
    fn RULE(*_, name: string, impl_fn: RuleImplFn)! {
        const idx = @as(u32, @intCast(_.rules.items.len));
        try _.rules.append(_.allocator, RegisteredRule{
            name: name,
            rule_idx: idx,
            impl_fn: impl_fn,
            gast_rule_id: INVALID_PROD_ID,
        });
    }

    /// Overrides an existing grammar rule's implementation.
    fn OVERRIDE_RULE(*_, name: string, impl_fn: RuleImplFn): bool {
        if (idx := _.findRuleIndex(name)) {
            _.rules.items[idx].impl_fn = impl_fn;
            return true;
        }
        return false;
    }

    // ========================================================================
    // Self-Analysis Pipeline (`performSelfAnalysis`)
    // ========================================================================

    /// Executes Chevrotain's 4-stage grammar analysis:
    /// 1. Recording Phase (builds GAST for every registered rule)
    /// 2. Grammar Resolution (links NonTerminals to Rules)
    /// 3. Grammar Validation (duplicate rules/occurrences, left recursion, ambiguous OR)
    /// 4. Follow Set & LL(k) Lookahead Construction
    fn performSelfAnalysis(*_)! {
        try _.perfTracer.beginPhase("performSelfAnalysis");
        _.grammar.clear();
        _.definitionErrors.deinit();
        _.definitionErrors = GrammarValidationResult.init(_.allocator);

        // Stage 1: Record all rules into GAST
        try _.perfTracer.beginPhase("recordRules");
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            const rname = _.rules.items[i].name;
            const impl_fn = _.rules.items[i].impl_fn;
            const gid = try _.recorder.beginRule(*_.grammar, rname);
            _.rules.items[i].gast_rule_id = gid;
            * = impl_fn(_, _.user_ctx);
            _.recorder.endRule();
        }
        _.perfTracer.endPhase();

        // Stage 2: Resolve NonTerminal references
        try _.perfTracer.beginPhase("resolveGrammar");
        const res_errs = try resolveGrammar(_.allocator, *_.grammar);
        _.allocator.free(res_errs);
        _.perfTracer.endPhase();

        // Stage 3: Validate grammar (unless skipValidations)
        if (!_.config.skipValidations) {
            try _.perfTracer.beginPhase("validateGrammar");
            _.definitionErrors.deinit();
            _.definitionErrors = try validateGrammar(_.allocator, &_.grammar, _.config.maxLookahead);
            _.perfTracer.endPhase();
        }

        // Stage 4: Compute FOLLOW sets for error recovery re-sync
        try _.perfTracer.beginPhase("computeFollows");
        _.recovery.reSyncFollows.deinit();
        _.recovery.reSyncFollows = try computeAllProdsFollows(_.allocator, &_.grammar);
        _.perfTracer.endPhase();

        // Stage 5: Build LL(k) lookahead tables
        try _.perfTracer.beginPhase("buildLookahead");
        const strategy = LLkLookaheadStrategy.init(_.config.maxLookahead);
        try _.lookaheadCache.buildFromGrammar(&_.grammar, strategy);
        _.perfTracer.endPhase();

        _.selfAnalysisPerformed = true;
        _.perfTracer.endPhase();
    }

    /// Returns a read-only pointer to the recorded GrammarModel.
    fn getGAstProductions(*_): *const GrammarModel {
        return &_.grammar;
    }

    /// Serializes the grammar to `ISerializedGast` (for `createSyntaxDiagramsCode`).
    fn getSerializedGastProductions(allocator: std.mem.Allocator): std.ArrayListUnmanaged(ISerializedGast)! {
        return try serializeGrammar(allocator, &_.grammar);
    }

    /// Constructs a `BaseCstVisitor` pre-populated with this parser's grammar rule names.
    fn getBaseCstVisitorConstructor(allocator: std.mem.Allocator): BaseCstVisitor! {
        let names: std.ArrayListUnmanaged(string) = .empty;
        defer names.deinit(allocator);
        for (r of _.rules.items) {
            try names.append(allocator, r.name);
        }
        return try BaseCstVisitor.init(allocator, names.items);
    }

    /// Constructs a `BaseCstVisitorWithDefaults` pre-populated with this parser's rule names.
    fn getBaseCstVisitorConstructorWithDefaults(allocator: std.mem.Allocator): BaseCstVisitor! {
        let names: std.ArrayListUnmanaged(string) = .empty;
        defer names.deinit(allocator);
        for (r of _.rules.items) {
            try names.append(allocator, r.name);
        }
        return try BaseCstVisitor.initWithDefaults(allocator, names.items);
    }

    // ========================================================================
    // Top-Level Rule Invocation (`parseRule`)
    // ========================================================================

    /// Invokes a top-level grammar rule by name on the current input token vector.
    /// Records `NotAllInputParsedException` if trailing unconsumed tokens remain.
    fn parseRule(*_, rule_name: string): ActionValue {
        if (_.recorder.recordingPhase) return ActionValue.empty();
        const ridx_opt = _.findRuleIndex(rule_name);
        if (ridx_opt == null) return ActionValue.empty();
        const ridx = ridx_opt.?;

        _.cst.clear();
        _.cstNodeStack.clearRetainingCapacity();
        _.activeRuleIdxStack.clearRetainingCapacity();
        _.recovery.reset();

        const res = _.invokeRuleInternal(ridx, 0, "");

        // Check for unconsumed trailing input (NotAllInputParsedException)
        if (!_.lexerAdapter.isAtEndOfInput() && !_.recovery.isBackTracking()) {
            const first_redundant = _.lexerAdapter.LA(1);
            const msg = DefaultParserErrorProvider.buildNotAllInputParsedMessage(
                _.allocator,
                NotAllInputParsedMessageOpts{
                    firstRedundant: first_redundant,
                    ruleName: rule_name,
                },
            ) catch "Redundant input, expecting EOF";
            _.ownedErrorMessages.append(_.allocator, msg) catch {};
            let exc = NotAllInputParsedException.init(msg, first_redundant);
            exc.context = _.recovery.captureContext(_.allocator) catch exc.context;
            _.errors.append(_.allocator, exc) catch {};
        }

        return res;
    }

    fn invokeRuleInternal(*_, rule_vec_idx: usize, occurrence: usize, cst_label: string): ActionValue {
        const reg = _.rules.items[rule_vec_idx];
        const is_top = _.activeRuleIdxStack.items.len == 0;

        _.activeRuleIdxStack.append(_.allocator, reg.rule_idx) catch {};
        _.recovery.pushRule(reg.name, occurrence) catch {};

        let created_cst_id: usize = INVALID_CST_NODE_ID;
        if (_.outputCst && !_.recovery.isBackTracking()) {
            created_cst_id = _.cst.createNode(reg.name) catch INVALID_CST_NODE_ID;
            if (is_top) {
                _.cst.root_id = created_cst_id;
            }
            _.cstNodeStack.append(_.allocator, created_cst_id) catch {};
        }

        const prev_recovery_flag = _.recovery.inRuleRecoveryMode;
        _.recovery.inRuleRecoveryMode = false;

        const ret_val = reg.impl_fn(_, _.user_ctx);

        // If error recovery triggered inside this rule, attempt in-rule re-sync to caller follow set
        if (_.recovery.inRuleRecoveryMode && _.config.recoveryEnabled && !_.recovery.isBackTracking()) {
            if (created_cst_id != INVALID_CST_NODE_ID) {
                _.cst.markRecovered(created_cst_id);
            }
            if (!is_top) {
                if (resync_set := _.recovery.collectCurrentRuleReSyncSet(_.allocator) catch null) {
                    let rs = resync_set;
                    defer rs.deinit(_.allocator);
                    if (target_tok := RecoveryContext.findReSyncTokenType(&_.lexerAdapter, rs.items)) {
                        if (skipped := RecoveryContext.reSyncTo(_.allocator, *_.lexerAdapter, target_tok) catch null) {
                            let sk = skipped;
                            if (_.errors.items.len > 0) {
                                const last_idx = _.errors.items.len - 1;
                                for (st of sk.items) {
                                    _.errors.items[last_idx].resyncedTokens.append(_.allocator, st) catch {};
                                }
                            }
                            sk.deinit(_.allocator);
                            _.recovery.inRuleRecoveryMode = false;
                        }
                    }
                }
            }
        }
        if (prev_recovery_flag) {
            _.recovery.inRuleRecoveryMode = true;
        }

        // Attach child CST node to parent CST node
        if (_.outputCst && !_.recovery.isBackTracking() && created_cst_id != INVALID_CST_NODE_ID) {
            if (_.cstNodeStack.items.len > 0) * = _.cstNodeStack.pop();
            if (_.cstNodeStack.items.len > 0) {
                const parent_cst_id = _.cstNodeStack.items[_.cstNodeStack.items.len - 1];
                const label = if (cst_label.len > 0) cst_label else reg.name;
                _.cst.addChildNode(
                    parent_cst_id,
                    created_cst_id,
                    label,
                    _.config.nodeLocationTracking == .full,
                    _.config.nodeLocationTracking == .onlyOffset,
                ) catch {};
            }
        }

        _.recovery.popRule();
        if (_.activeRuleIdxStack.items.len > 0) * = _.activeRuleIdxStack.pop();

        if (_.outputCst && created_cst_id != INVALID_CST_NODE_ID) {
            return ActionValue.fromNodeId(created_cst_id);
        }
        return ret_val;
    }

    fn currentRuleIdx(): u32 {
        if (_.activeRuleIdxStack.items.len == 0) return 0;
        return _.activeRuleIdxStack.items[_.activeRuleIdxStack.items.len - 1];
    }

    // ========================================================================
    // Lookahead & Cursor Primitives (`LA`, `SKIP_TOKEN`, `GATE`, `ACTION`, `BACKTRACK`)
    // ========================================================================

    fn LA(how_much: usize): IToken {
        return _.lexerAdapter.LA(how_much);
    }

    fn SKIP_TOKEN(*_): IToken {
        if (_.recorder.recordingPhase) return createEofToken();
        return _.lexerAdapter.skipToken();
    }

    /// Evaluates a predicate gate (`true` unconditionally during recording phase).
    fn GATE(cond: bool): bool {
        if (_.recorder.recordingPhase) return true;
        return cond;
    }

    /// Runs a side-effecting action callback only during parsing (skipped during recording phase).
    fn ACTION(*_, cb: DslBlockFn): ActionValue {
        if (_.recorder.recordingPhase) return ActionValue.empty();
        return cb(_, _.user_ctx);
    }

    /// Speculatively parses `rule_name` without mutating lexer position, CST, or errors.
    /// Returns `true` if the rule matched without producing any new recognition errors.
    fn BACKTRACK(*_, rule_name: string): bool {
        if (_.recorder.recordingPhase) return true;
        const ridx_opt = _.findRuleIndex(rule_name);
        if (ridx_opt == null) return false;

        const saved = _.lexerAdapter.saveState(_.errors.items.len);
        const saved_rec_mode = _.recovery.inRuleRecoveryMode;
        _.recovery.backtrackDepth += 1;

        * = _.invokeRuleInternal(ridx_opt.?, 0, "");

        const new_errors = _.errors.items.len - saved.errorsLen;
        // Roll back any errors recorded during backtracking
        while (_.errors.items.len > saved.errorsLen) {
            if (popped := _.errors.pop()) {
                let tmp = popped;
                tmp.deinit(_.allocator);
            }
        }

        _.recovery.backtrackDepth -= 1;
        _.recovery.inRuleRecoveryMode = saved_rec_mode;
        _.lexerAdapter.restoreState(saved);
        return new_errors == 0;
    }

    // ========================================================================
    // CONSUME / CONSUME1..9
    // ========================================================================

    fn consumeInternal(*_, idx: usize, tok_type: TokenType, opts: ConsumeMethodOpts): IToken {
        if (_.recorder.recordingPhase) {
            _.recorder.recordTerminal(*_.grammar, tok_type, idx) catch {};
            return createEofToken();
        }

        if (_.recovery.inRuleRecoveryMode) {
            return RecoveryContext.createVirtualInsertedToken(tok_type);
        }

        const next_tok = _.lexerAdapter.LA(1);
        const matched = if (_.hasCategories || _.config.dynamicTokensEnabled)
            tokenMatcher(next_tok, tok_type)
        else
            tokenStructuredMatcherNoCategories(next_tok, tok_type);

        if (matched) {
            const consumed = _.lexerAdapter.consumeToken();
            _.attachTerminalToCurrentCst(consumed, tok_type, opts.LABEL);
            return consumed;
        }

        // Mismatch: build and record MismatchedTokenException
        const prev_tok = _.lexerAdapter.lastConsumedToken();
        const msg = if (opts.ERR_MSG.len > 0)
            (_.allocator.dupe(u8, opts.ERR_MSG) catch opts.ERR_MSG)
        else
            (DefaultParserErrorProvider.buildMismatchTokenMessage(
                _.allocator,
                MismatchTokenMessageOpts{
                    expected: tok_type,
                    actual: next_tok,
                    previous: prev_tok,
                    ruleName: _.recovery.currentRuleName(),
                },
            ) catch "Mismatched token");

        _.ownedErrorMessages.append(_.allocator, msg) catch {};
        let exc = MismatchedTokenException.init(msg, next_tok, prev_tok);
        exc.context = _.recovery.captureContext(_.allocator) catch exc.context;
        _.errors.append(_.allocator, exc) catch {};

        // Attempt error recovery if enabled and not backtracking
        if (_.config.recoveryEnabled && !_.recovery.isBackTracking()) {
            // Strategy 1: Single-token deletion (if LA(2) matches expected)
            const la2 = _.lexerAdapter.LA(2);
            if (_.recovery.canRecoverWithSingleTokenDeletion(tok_type, la2)) {
                * = _.lexerAdapter.skipToken(); // delete unexpected LA(1)
                const recovered_tok = _.lexerAdapter.consumeToken();
                _.attachTerminalToCurrentCst(recovered_tok, tok_type, opts.LABEL);
                return recovered_tok;
            }

            // Strategy 2: Single-token insertion (synthesize virtual token without advancing cursor)
            if (_.recovery.canRecoverWithSingleTokenInsertion(tok_type, next_tok, [])) {
                const inserted = RecoveryContext.createVirtualInsertedToken(tok_type);
                _.attachTerminalToCurrentCst(inserted, tok_type, opts.LABEL);
                return inserted;
            }

            // Strategy 3: Mark in-rule recovery mode to re-sync at rule boundary
            _.recovery.inRuleRecoveryMode = true;
        }

        return RecoveryContext.createVirtualInsertedToken(tok_type);
    }

    fn attachTerminalToCurrentCst(*_, tok: IToken, tok_type: TokenType, custom_label: string) {
        if (!_.outputCst || _.recovery.isBackTracking()) return;
        if (_.cstNodeStack.items.len == 0) return;
        const curr_node_id = _.cstNodeStack.items[_.cstNodeStack.items.len - 1];
        const label = if (custom_label.len > 0) custom_label else tokenName(tok_type);
        _.cst.addTerminal(
            curr_node_id,
            tok,
            label,
            _.config.nodeLocationTracking == .full,
            _.config.nodeLocationTracking == .onlyOffset,
        ) catch {};
    }

    fn CONSUME(*_, tok_type: TokenType): IToken { return _.consumeInternal(1, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME_OPTS(*_, tok_type: TokenType, opts: ConsumeMethodOpts): IToken { return _.consumeInternal(1, tok_type, opts); }
    fn CONSUME1(*_, tok_type: TokenType): IToken { return _.consumeInternal(1, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME2(*_, tok_type: TokenType): IToken { return _.consumeInternal(2, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME3(*_, tok_type: TokenType): IToken { return _.consumeInternal(3, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME4(*_, tok_type: TokenType): IToken { return _.consumeInternal(4, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME5(*_, tok_type: TokenType): IToken { return _.consumeInternal(5, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME6(*_, tok_type: TokenType): IToken { return _.consumeInternal(6, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME7(*_, tok_type: TokenType): IToken { return _.consumeInternal(7, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME8(*_, tok_type: TokenType): IToken { return _.consumeInternal(8, tok_type, ConsumeMethodOpts{}); }
    fn CONSUME9(*_, tok_type: TokenType): IToken { return _.consumeInternal(9, tok_type, ConsumeMethodOpts{}); }

    // ========================================================================
    // SUBRULE / SUBRULE1..9
    // ========================================================================

    fn subruleInternal(*_, idx: usize, rule_name: string, opts: SubruleMethodOpts): ActionValue {
        if (_.recorder.recordingPhase) {
            _.recorder.recordNonTerminal(*_.grammar, rule_name, idx) catch {};
            return ActionValue.empty();
        }
        if (_.recovery.inRuleRecoveryMode) {
            return ActionValue.empty();
        }
        if (ridx := _.findRuleIndex(rule_name)) {
            return _.invokeRuleInternal(ridx, idx, opts.LABEL);
        }
        return ActionValue.empty();
    }

    fn SUBRULE(*_, rule_name: string): ActionValue { return _.subruleInternal(1, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE_OPTS(*_, rule_name: string, opts: SubruleMethodOpts): ActionValue { return _.subruleInternal(1, rule_name, opts); }
    fn SUBRULE1(*_, rule_name: string): ActionValue { return _.subruleInternal(1, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE2(*_, rule_name: string): ActionValue { return _.subruleInternal(2, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE3(*_, rule_name: string): ActionValue { return _.subruleInternal(3, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE4(*_, rule_name: string): ActionValue { return _.subruleInternal(4, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE5(*_, rule_name: string): ActionValue { return _.subruleInternal(5, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE6(*_, rule_name: string): ActionValue { return _.subruleInternal(6, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE7(*_, rule_name: string): ActionValue { return _.subruleInternal(7, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE8(*_, rule_name: string): ActionValue { return _.subruleInternal(8, rule_name, SubruleMethodOpts{}); }
    fn SUBRULE9(*_, rule_name: string): ActionValue { return _.subruleInternal(9, rule_name, SubruleMethodOpts{}); }

    // ========================================================================
    // OPTION / OPTION1..9
    // ========================================================================

    fn optionInternal(*_, idx: usize, def_fn: DslBlockFn, opts: OptionMethodOpts): ActionValue {
        if (_.recorder.recordingPhase) {
            _.recorder.beginOption(*_.grammar, idx, opts) catch {};
            * = def_fn(_, _.user_ctx);
            _.recorder.popContainer();
            return ActionValue.empty();
        }
        if (_.recovery.inRuleRecoveryMode) return ActionValue.empty();
        if (opts.has_gate && !opts.gate_result) return ActionValue.empty();

        const key = getKeyForAutomaticLookahead(_.currentRuleIdx(), METHOD_TYPE_OPTION, idx);
        if (_.lookaheadCache.matchesOptional(key, _.lexerAdapter.tokVector, _.lexerAdapter.currIdx)) {
            return def_fn(_, _.user_ctx);
        }
        return ActionValue.empty();
    }

    fn OPTION(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(1, def_fn, OptionMethodOpts{}); }
    fn OPTION_OPTS(*_, def_fn: DslBlockFn, opts: OptionMethodOpts): ActionValue { return _.optionInternal(1, def_fn, opts); }
    fn OPTION1(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(1, def_fn, OptionMethodOpts{}); }
    fn OPTION2(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(2, def_fn, OptionMethodOpts{}); }
    fn OPTION3(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(3, def_fn, OptionMethodOpts{}); }
    fn OPTION4(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(4, def_fn, OptionMethodOpts{}); }
    fn OPTION5(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(5, def_fn, OptionMethodOpts{}); }
    fn OPTION6(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(6, def_fn, OptionMethodOpts{}); }
    fn OPTION7(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(7, def_fn, OptionMethodOpts{}); }
    fn OPTION8(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(8, def_fn, OptionMethodOpts{}); }
    fn OPTION9(*_, def_fn: DslBlockFn): ActionValue { return _.optionInternal(9, def_fn, OptionMethodOpts{}); }

    // ========================================================================
    // OR / OR1..9
    // ========================================================================

    fn orInternal(*_, idx: usize, alts: []const OrAltDef, opts: OrMethodOpts): ActionValue {
        if (_.recorder.recordingPhase) {
            let has_preds = false;
            for (a of alts) {
                if (a.GATE != null) {
                    has_preds = true;
                    break;
                }
            }
            _.recorder.beginAlternation(*_.grammar, idx, opts, has_preds) catch {};
            for (a of alts) {
                _.recorder.beginAlternative(*_.grammar, a.NAME, a.IGNORE_AMBIGUITIES) catch {};
                * = a.ALT(_, _.user_ctx);
                _.recorder.popContainer();
            }
            _.recorder.popContainer();
            return ActionValue.empty();
        }

        if (_.recovery.inRuleRecoveryMode) return ActionValue.empty();

        const key = getKeyForAutomaticLookahead(_.currentRuleIdx(), METHOD_TYPE_ALTERNATION, idx);

        // Evaluate gate predicates if any alternative has a GATE
        let has_any_gate = false;
        let gate_buf: [64]bool = [true; 64];
        let g_i: usize = 0;
        while (g_i < alts.len && g_i < 64) : (g_i += 1) {
            if (gfn := alts[g_i].GATE) {
                has_any_gate = true;
                gate_buf[g_i] = gfn(_, _.user_ctx);
            } else {
                gate_buf[g_i] = true;
            }
        }

        const chosen_opt: usize? = if (has_any_gate)
            _.lookaheadCache.chooseAlternationWithGates(
                key,
                _.lexerAdapter.tokVector,
                _.lexerAdapter.currIdx,
                gate_buf[0..alts.len],
            )
        else
            _.lookaheadCache.chooseAlternation(key, _.lexerAdapter.tokVector, _.lexerAdapter.currIdx);

        if (chosen_idx := chosen_opt) {
            if (chosen_idx < alts.len) {
                return alts[chosen_idx].ALT(_, _.user_ctx);
            }
        }

        // No viable alternative matched -> record NoViableAltException
        const la1 = _.lexerAdapter.LA(1);
        const prev = _.lexerAdapter.lastConsumedToken();
        let actual_slice: [1]IToken = [la1];
        const msg = DefaultParserErrorProvider.buildNoViableAltMessage(
            _.allocator,
            NoViableAltMessageOpts{
                expectedPathsPerAlt: [],
                actual: actual_slice[0..1],
                previous: prev,
                customUserDescription: opts.ERR_MSG,
                ruleName: _.recovery.currentRuleName(),
            },
        ) catch "No viable alternative";
        _.ownedErrorMessages.append(_.allocator, msg) catch {};
        let exc = NoViableAltException.init(msg, la1, prev);
        exc.context = _.recovery.captureContext(_.allocator) catch exc.context;
        _.errors.append(_.allocator, exc) catch {};

        if (_.config.recoveryEnabled && !_.recovery.isBackTracking()) {
            _.recovery.inRuleRecoveryMode = true;
        }
        return ActionValue.empty();
    }

    fn OR(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(1, alts, OrMethodOpts{}); }
    fn OR_OPTS(*_, alts: []const OrAltDef, opts: OrMethodOpts): ActionValue { return _.orInternal(1, alts, opts); }
    fn OR1(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(1, alts, OrMethodOpts{}); }
    fn OR2(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(2, alts, OrMethodOpts{}); }
    fn OR3(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(3, alts, OrMethodOpts{}); }
    fn OR4(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(4, alts, OrMethodOpts{}); }
    fn OR5(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(5, alts, OrMethodOpts{}); }
    fn OR6(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(6, alts, OrMethodOpts{}); }
    fn OR7(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(7, alts, OrMethodOpts{}); }
    fn OR8(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(8, alts, OrMethodOpts{}); }
    fn OR9(*_, alts: []const OrAltDef): ActionValue { return _.orInternal(9, alts, OrMethodOpts{}); }

    // ========================================================================
    // MANY / MANY1..9
    // ========================================================================

    fn manyInternal(*_, idx: usize, def_fn: DslBlockFn, opts: ManyMethodOpts) {
        if (_.recorder.recordingPhase) {
            _.recorder.beginMany(*_.grammar, idx, opts) catch {};
            * = def_fn(_, _.user_ctx);
            _.recorder.popContainer();
            return;
        }
        if (_.recovery.inRuleRecoveryMode) return;
        if (opts.has_gate && !opts.gate_result) return;

        const key = getKeyForAutomaticLookahead(_.currentRuleIdx(), METHOD_TYPE_REPETITION, idx);
        while (!_.recovery.inRuleRecoveryMode &&
            _.lookaheadCache.matchesOptional(key, _.lexerAdapter.tokVector, _.lexerAdapter.currIdx))
        {
            const prev_idx = _.lexerAdapter.currIdx;
            * = def_fn(_, _.user_ctx);
            // Infinite loop guard when an iteration consumes no tokens
            if (_.lexerAdapter.currIdx == prev_idx) break;
        }
    }

    fn MANY(*_, def_fn: DslBlockFn) { _.manyInternal(1, def_fn, ManyMethodOpts{}); }
    fn MANY_OPTS(*_, def_fn: DslBlockFn, opts: ManyMethodOpts) { _.manyInternal(1, def_fn, opts); }
    fn MANY1(*_, def_fn: DslBlockFn) { _.manyInternal(1, def_fn, ManyMethodOpts{}); }
    fn MANY2(*_, def_fn: DslBlockFn) { _.manyInternal(2, def_fn, ManyMethodOpts{}); }
    fn MANY3(*_, def_fn: DslBlockFn) { _.manyInternal(3, def_fn, ManyMethodOpts{}); }
    fn MANY4(*_, def_fn: DslBlockFn) { _.manyInternal(4, def_fn, ManyMethodOpts{}); }
    fn MANY5(*_, def_fn: DslBlockFn) { _.manyInternal(5, def_fn, ManyMethodOpts{}); }
    fn MANY6(*_, def_fn: DslBlockFn) { _.manyInternal(6, def_fn, ManyMethodOpts{}); }
    fn MANY7(*_, def_fn: DslBlockFn) { _.manyInternal(7, def_fn, ManyMethodOpts{}); }
    fn MANY8(*_, def_fn: DslBlockFn) { _.manyInternal(8, def_fn, ManyMethodOpts{}); }
    fn MANY9(*_, def_fn: DslBlockFn) { _.manyInternal(9, def_fn, ManyMethodOpts{}); }

    // ========================================================================
    // MANY_SEP / MANY_SEP1..9
    // ========================================================================

    fn manySepInternal(*_, idx: usize, opts: ManySepMethodOpts, def_fn: DslBlockFn) {
        if (_.recorder.recordingPhase) {
            _.recorder.beginManySep(*_.grammar, idx, opts) catch {};
            * = def_fn(_, _.user_ctx);
            _.recorder.popContainer();
            return;
        }
        if (_.recovery.inRuleRecoveryMode) return;
        if (opts.has_gate && !opts.gate_result) return;

        const key = getKeyForAutomaticLookahead(_.currentRuleIdx(), METHOD_TYPE_REPETITION_WITH_SEP, idx);
        if (!_.lookaheadCache.matchesOptional(key, _.lexerAdapter.tokVector, _.lexerAdapter.currIdx)) {
            return;
        }

        // First iteration
        * = def_fn(_, _.user_ctx);

        // Subsequent separator-prefixed iterations
        while (!_.recovery.inRuleRecoveryMode) {
            const next_tok = _.lexerAdapter.LA(1);
            const sep_match = if (_.hasCategories || _.config.dynamicTokensEnabled)
                tokenMatcher(next_tok, opts.SEP)
            else
                tokenStructuredMatcherNoCategories(next_tok, opts.SEP);
            if (!sep_match) break;

            const sep_tok = _.lexerAdapter.consumeToken();
            _.attachTerminalToCurrentCst(sep_tok, opts.SEP, "");
            const prev_idx = _.lexerAdapter.currIdx;
            * = def_fn(_, _.user_ctx);
            if (_.lexerAdapter.currIdx == prev_idx) break;
        }
    }

    fn MANY_SEP(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(1, opts, def_fn); }
    fn MANY_SEP1(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(1, opts, def_fn); }
    fn MANY_SEP2(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(2, opts, def_fn); }
    fn MANY_SEP3(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(3, opts, def_fn); }
    fn MANY_SEP4(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(4, opts, def_fn); }
    fn MANY_SEP5(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(5, opts, def_fn); }
    fn MANY_SEP6(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(6, opts, def_fn); }
    fn MANY_SEP7(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(7, opts, def_fn); }
    fn MANY_SEP8(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(8, opts, def_fn); }
    fn MANY_SEP9(*_, opts: ManySepMethodOpts, def_fn: DslBlockFn) { _.manySepInternal(9, opts, def_fn); }

    // ========================================================================
    // AT_LEAST_ONE / AT_LEAST_ONE1..9
    // ========================================================================

    fn atLeastOneInternal(*_, idx: usize, def_fn: DslBlockFn, opts: AtLeastOneMethodOpts) {
        if (_.recorder.recordingPhase) {
            _.recorder.beginAtLeastOne(*_.grammar, idx, opts) catch {};
            * = def_fn(_, _.user_ctx);
            _.recorder.popContainer();
            return;
        }
        if (_.recovery.inRuleRecoveryMode) return;

        const key = getKeyForAutomaticLookahead(_.currentRuleIdx(), METHOD_TYPE_REPETITION_MANDATORY, idx);
        if ((opts.has_gate && !opts.gate_result) ||
            !_.lookaheadCache.matchesOptional(key, _.lexerAdapter.tokVector, _.lexerAdapter.currIdx))
        {
            const la1 = _.lexerAdapter.LA(1);
            const prev = _.lexerAdapter.lastConsumedToken();
            let actual_slice: [1]IToken = [la1];
            const msg = DefaultParserErrorProvider.buildEarlyExitMessage(
                _.allocator,
                EarlyExitMessageOpts{
                    expectedIterationPaths: [],
                    actual: actual_slice[0..1],
                    previous: prev,
                    customUserDescription: opts.ERR_MSG,
                    ruleName: _.recovery.currentRuleName(),
                },
            ) catch "Early exit: expected at least one iteration";
            _.ownedErrorMessages.append(_.allocator, msg) catch {};
            let exc = EarlyExitException.init(msg, la1, prev);
            exc.context = _.recovery.captureContext(_.allocator) catch exc.context;
            _.errors.append(_.allocator, exc) catch {};
            if (_.config.recoveryEnabled && !_.recovery.isBackTracking()) {
                _.recovery.inRuleRecoveryMode = true;
            }
            return;
        }

        // First mandatory iteration
        const first_idx = _.lexerAdapter.currIdx;
        * = def_fn(_, _.user_ctx);
        if (_.lexerAdapter.currIdx == first_idx) return;

        // Subsequent iterations
        while (!_.recovery.inRuleRecoveryMode &&
            _.lookaheadCache.matchesOptional(key, _.lexerAdapter.tokVector, _.lexerAdapter.currIdx))
        {
            const prev_idx = _.lexerAdapter.currIdx;
            * = def_fn(_, _.user_ctx);
            if (_.lexerAdapter.currIdx == prev_idx) break;
        }
    }

    fn AT_LEAST_ONE(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(1, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE_OPTS(*_, def_fn: DslBlockFn, opts: AtLeastOneMethodOpts) { _.atLeastOneInternal(1, def_fn, opts); }
    fn AT_LEAST_ONE1(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(1, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE2(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(2, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE3(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(3, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE4(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(4, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE5(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(5, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE6(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(6, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE7(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(7, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE8(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(8, def_fn, AtLeastOneMethodOpts{}); }
    fn AT_LEAST_ONE9(*_, def_fn: DslBlockFn) { _.atLeastOneInternal(9, def_fn, AtLeastOneMethodOpts{}); }

    // ========================================================================
    // AT_LEAST_ONE_SEP / AT_LEAST_ONE_SEP1..9
    // ========================================================================

    fn atLeastOneSepInternal(*_, idx: usize, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) {
        if (_.recorder.recordingPhase) {
            _.recorder.beginAtLeastOneSep(*_.grammar, idx, opts) catch {};
            * = def_fn(_, _.user_ctx);
            _.recorder.popContainer();
            return;
        }
        if (_.recovery.inRuleRecoveryMode) return;

        const key = getKeyForAutomaticLookahead(_.currentRuleIdx(), METHOD_TYPE_REPETITION_MANDATORY_WITH_SEP, idx);
        if ((opts.has_gate && !opts.gate_result) ||
            !_.lookaheadCache.matchesOptional(key, _.lexerAdapter.tokVector, _.lexerAdapter.currIdx))
        {
            const la1 = _.lexerAdapter.LA(1);
            const prev = _.lexerAdapter.lastConsumedToken();
            let actual_slice: [1]IToken = [la1];
            const msg = DefaultParserErrorProvider.buildEarlyExitMessage(
                _.allocator,
                EarlyExitMessageOpts{
                    expectedIterationPaths: [],
                    actual: actual_slice[0..1],
                    previous: prev,
                    customUserDescription: opts.ERR_MSG,
                    ruleName: _.recovery.currentRuleName(),
                },
            ) catch "Early exit: expected at least one separated iteration";
            _.ownedErrorMessages.append(_.allocator, msg) catch {};
            let exc = EarlyExitException.init(msg, la1, prev);
            exc.context = _.recovery.captureContext(_.allocator) catch exc.context;
            _.errors.append(_.allocator, exc) catch {};
            if (_.config.recoveryEnabled && !_.recovery.isBackTracking()) {
                _.recovery.inRuleRecoveryMode = true;
            }
            return;
        }

        // First mandatory iteration
        * = def_fn(_, _.user_ctx);

        // Subsequent separator-prefixed iterations
        while (!_.recovery.inRuleRecoveryMode) {
            const next_tok = _.lexerAdapter.LA(1);
            const sep_match = if (_.hasCategories || _.config.dynamicTokensEnabled)
                tokenMatcher(next_tok, opts.SEP)
            else
                tokenStructuredMatcherNoCategories(next_tok, opts.SEP);
            if (!sep_match) break;

            const sep_tok = _.lexerAdapter.consumeToken();
            _.attachTerminalToCurrentCst(sep_tok, opts.SEP, "");
            const prev_idx = _.lexerAdapter.currIdx;
            * = def_fn(_, _.user_ctx);
            if (_.lexerAdapter.currIdx == prev_idx) break;
        }
    }

    fn AT_LEAST_ONE_SEP(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(1, opts, def_fn); }
    fn AT_LEAST_ONE_SEP1(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(1, opts, def_fn); }
    fn AT_LEAST_ONE_SEP2(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(2, opts, def_fn); }
    fn AT_LEAST_ONE_SEP3(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(3, opts, def_fn); }
    fn AT_LEAST_ONE_SEP4(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(4, opts, def_fn); }
    fn AT_LEAST_ONE_SEP5(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(5, opts, def_fn); }
    fn AT_LEAST_ONE_SEP6(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(6, opts, def_fn); }
    fn AT_LEAST_ONE_SEP7(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(7, opts, def_fn); }
    fn AT_LEAST_ONE_SEP8(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(8, opts, def_fn); }
    fn AT_LEAST_ONE_SEP9(*_, opts: AtLeastOneSepMethodOpts, def_fn: DslBlockFn) { _.atLeastOneSepInternal(9, opts, def_fn); }
}

// ============================================================================
// Public Parser Facades: CstParser, EmbeddedActionsParser, Parser
// ============================================================================

/// Chevrotain `CstParser`: automatically constructs a Concrete Syntax Tree (`CstTree`).
pub struct CstParser {
    engine: ParserEngine,

    static fn init(
        allocator: std.mem.Allocator,
        token_vocabulary: []const TokenType,
        config: IParserConfig,
    ): CstParser! {
        return CstParser{
            engine: try ParserEngine.init(allocator, token_vocabulary, config, true),
        };
    }

    fn deinit(*_) { _.engine.deinit(); }
    fn setUserContext(*_, ctx: *!?) { _.engine.setUserContext(ctx); }
    fn RULE(*_, name: string, impl_fn: RuleImplFn)! { try _.engine.RULE(name, impl_fn); }
    fn OVERRIDE_RULE(*_, name: string, impl_fn: RuleImplFn): bool { return _.engine.OVERRIDE_RULE(name, impl_fn); }
    fn performSelfAnalysis(*_)! { try _.engine.performSelfAnalysis(); }
    fn setInput(*_, tokens: []const IToken) { _.engine.setInput(tokens); }
    fn input(*_, tokens: []const IToken) { _.engine.setInput(tokens); }
    fn reset(*_) { _.engine.reset(); }
    fn parseRule(*_, rule_name: string): usize {
        const v = _.engine.parseRule(rule_name);
        return v.node_id;
    }
    fn errors(): []const IRecognitionException { return _.engine.errors.items; }
    fn cst(*_): *const CstTree { return &_.engine.cst; }
    fn getGAstProductions(*_): *const GrammarModel { return _.engine.getGAstProductions(); }
    fn getSerializedGastProductions(allocator: std.mem.Allocator): std.ArrayListUnmanaged(ISerializedGast)! {
        return try _.engine.getSerializedGastProductions(allocator);
    }
    fn getBaseCstVisitorConstructor(allocator: std.mem.Allocator): BaseCstVisitor! {
        return try _.engine.getBaseCstVisitorConstructor(allocator);
    }
    fn getBaseCstVisitorConstructorWithDefaults(allocator: std.mem.Allocator): BaseCstVisitor! {
        return try _.engine.getBaseCstVisitorConstructorWithDefaults(allocator);
    }
}

/// Chevrotain `EmbeddedActionsParser`: returns values directly from rule implementations without CST overhead.
pub struct EmbeddedActionsParser {
    engine: ParserEngine,

    static fn init(
        allocator: std.mem.Allocator,
        token_vocabulary: []const TokenType,
        config: IParserConfig,
    ): EmbeddedActionsParser! {
        return EmbeddedActionsParser{
            engine: try ParserEngine.init(allocator, token_vocabulary, config, false),
        };
    }

    fn deinit(*_) { _.engine.deinit(); }
    fn setUserContext(*_, ctx: *!?) { _.engine.setUserContext(ctx); }
    fn RULE(*_, name: string, impl_fn: RuleImplFn)! { try _.engine.RULE(name, impl_fn); }
    fn OVERRIDE_RULE(*_, name: string, impl_fn: RuleImplFn): bool { return _.engine.OVERRIDE_RULE(name, impl_fn); }
    fn performSelfAnalysis(*_)! { try _.engine.performSelfAnalysis(); }
    fn setInput(*_, tokens: []const IToken) { _.engine.setInput(tokens); }
    fn input(*_, tokens: []const IToken) { _.engine.setInput(tokens); }
    fn reset(*_) { _.engine.reset(); }
    fn parseRule(*_, rule_name: string): ActionValue { return _.engine.parseRule(rule_name); }
    fn errors(): []const IRecognitionException { return _.engine.errors.items; }
    fn getGAstProductions(*_): *const GrammarModel { return _.engine.getGAstProductions(); }
    fn getSerializedGastProductions(allocator: std.mem.Allocator): std.ArrayListUnmanaged(ISerializedGast)! {
        return try _.engine.getSerializedGastProductions(allocator);
    }
}

/// Deprecated `Parser` shim matching upstream `api.ts`.
pub struct Parser {
    static fn deprecationMessage(): string {
        return "The Parser class has been deprecated, use CstParser or EmbeddedActionsParser instead.";
    }
}
