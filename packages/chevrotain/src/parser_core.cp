// Chevrotain Parser Core: configuration, DSL options, LexerAdapter, ParserRecorder,
// PerfTracer, and Error Recovery state & helper algorithms.
import { strEq } from "cap:ascii";
import {
    TokenType,
    IToken,
    EOF,
    EOF_TOKEN_IDX,
    INVALID_OFFSET,
    createEofToken,
    tokenMatcher,
    tokenStructuredMatcherNoCategories,
    tokenName,
} from "./tokens.cp";
import {
    IN,
    INVALID_PROD_ID,
    ProdKind,
    Production,
    GrammarModel,
} from "./gast.cp";
import {
    FollowMap,
    buildBetweenProdsFollowPrefix,
} from "./grammar_analysis.cp";
import {
    DEFAULT_MAX_LOOKAHEAD,
    peekTokenLA,
} from "./lookahead.cp";
import {
    IRecognitionException,
    IRecognizerContext,
} from "./errors.cp";
const std = @import("std");

/// CST node location tracking mode (matches upstream `nodeLocationTrackingOptions`).
pub enum NodeLocationTracking {
    none,
    onlyOffset,
    full,
}

/// Parser configuration options matching upstream `IParserConfig`.
pub struct IParserConfig {
    /// Enable automatic error recovery (single-token insertion/deletion & re-sync).
    recoveryEnabled: bool = false,
    /// Maximum LL(k) lookahead depth.
    maxLookahead: usize = DEFAULT_MAX_LOOKAHEAD,
    /// Skip grammar validations during `performSelfAnalysis`.
    skipValidations: bool = false,
    /// CST node location tracking granularity.
    nodeLocationTracking: NodeLocationTracking = .none,
    /// Emit initialization performance traces.
    traceInitPerf: bool = false,
    /// Enable dynamic tokens (disable category-free fast path).
    dynamicTokensEnabled: bool = false,
}

/// Default parser configuration.
pub const DEFAULT_PARSER_CONFIG: IParserConfig = IParserConfig{};

/// Tagged value returned by `EmbeddedActionsParser` rules and actions.
pub enum ActionValueKind {
    Empty,
    Int,
    Float,
    Bool,
    String,
    Token,
    CstNodeId,
    Ptr,
}

pub struct ActionValue {
    kind: ActionValueKind = .Empty,
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,
    str_val: string = "",
    token_val: IToken = IToken{},
    node_id: usize = std.math.maxInt(usize),
    ptr_val: *!? = null,

    static fn empty(): ActionValue { return ActionValue{ kind: .Empty }; }
    static fn fromInt(v: i64): ActionValue { return ActionValue{ kind: .Int, int_val: v }; }
    static fn fromFloat(v: f64): ActionValue { return ActionValue{ kind: .Float, float_val: v }; }
    static fn fromBool(v: bool): ActionValue { return ActionValue{ kind: .Bool, bool_val: v }; }
    static fn fromString(v: string): ActionValue { return ActionValue{ kind: .String, str_val: v }; }
    static fn fromToken(t: IToken): ActionValue { return ActionValue{ kind: .Token, token_val: t }; }
    static fn fromNodeId(id: usize): ActionValue { return ActionValue{ kind: .CstNodeId, node_id: id }; }
    static fn fromPtr(p: *!?): ActionValue { return ActionValue{ kind: .Ptr, ptr_val: p }; }

    fn isEmpty(): bool {
        return _.kind == .Empty;
    }
}

/// Helper matching upstream `EMPTY_ALT(value)` for empty alternatives in `OR`.
pub fn EMPTY_ALT(val: ActionValue): ActionValue {
    return val;
}

// ============================================================================
// DSL Method Options Structs
// ============================================================================

/// Options for `CONSUME` / `CONSUME1..9`.
pub struct ConsumeMethodOpts {
    ERR_MSG: string = "",
    LABEL: string = "",
}

/// Options for `SUBRULE` / `SUBRULE1..9`.
pub struct SubruleMethodOpts {
    LABEL: string = "",
    ARGS: *!? = null,
}

/// Options for `OPTION` / `OPTION1..9`.
pub struct OptionMethodOpts {
    NAME: string = "",
    MAX_LOOKAHEAD: usize = 0,
    has_gate: bool = false,
    gate_result: bool = true,
}

/// Options for `MANY` / `MANY1..9`.
pub struct ManyMethodOpts {
    NAME: string = "",
    MAX_LOOKAHEAD: usize = 0,
    has_gate: bool = false,
    gate_result: bool = true,
}

/// Options for `MANY_SEP` / `MANY_SEP1..9`.
pub struct ManySepMethodOpts {
    SEP: TokenType = EOF,
    NAME: string = "",
    MAX_LOOKAHEAD: usize = 0,
    has_gate: bool = false,
    gate_result: bool = true,
}

/// Options for `AT_LEAST_ONE` / `AT_LEAST_ONE1..9`.
pub struct AtLeastOneMethodOpts {
    NAME: string = "",
    ERR_MSG: string = "",
    MAX_LOOKAHEAD: usize = 0,
    has_gate: bool = false,
    gate_result: bool = true,
}

/// Options for `AT_LEAST_ONE_SEP` / `AT_LEAST_ONE_SEP1..9`.
pub struct AtLeastOneSepMethodOpts {
    SEP: TokenType = EOF,
    NAME: string = "",
    ERR_MSG: string = "",
    MAX_LOOKAHEAD: usize = 0,
    has_gate: bool = false,
    gate_result: bool = true,
}

/// Options for `OR` / `OR1..9`.
pub struct OrMethodOpts {
    NAME: string = "",
    ERR_MSG: string = "",
    MAX_LOOKAHEAD: usize = 0,
    IGNORE_AMBIGUITIES: bool = false,
}

// ============================================================================
// LexerAdapter (mirrors `parse/parser/traits/lexer_adapter.ts`)
// ============================================================================

/// Saved snapshot of the parser's input cursor (used by `BACKTRACK`).
pub struct LexerAdapterState {
    currIdx: usize = 0,
    errorsLen: usize = 0,
}

/// Manages the input token vector and lookahead cursor `LA(k)`.
pub struct LexerAdapter {
    tokVector: []const IToken = [],
    currIdx: usize = 0,

    fn reset(*_) {
        _.currIdx = 0;
    }

    fn setInput(*_, tokens: []const IToken) {
        _.tokVector = tokens;
        _.currIdx = 0;
    }

    fn inputLen(): usize {
        return _.tokVector.len;
    }

    fn isAtEndOfInput(): bool {
        return _.currIdx >= _.tokVector.len;
    }

    /// 1-based lookahead: `LA(1)` is the next unconsumed token; `LA(0)` is the last consumed token.
    fn LA(how_much: usize): IToken {
        return peekTokenLA(_.tokVector, _.currIdx, how_much);
    }

    /// Consumes and returns the current token, advancing `currIdx`. Returns EOF if past end.
    fn consumeToken(*_): IToken {
        if (_.currIdx >= _.tokVector.len) {
            return createEofToken();
        }
        const tok = _.tokVector[_.currIdx];
        _.currIdx += 1;
        return tok;
    }

    /// Skips and returns the current token (`SKIP_TOKEN`).
    fn skipToken(*_): IToken {
        return _.consumeToken();
    }

    /// Returns the most recently consumed token (or EOF if at start).
    fn lastConsumedToken(): IToken {
        if (_.currIdx == 0 || _.currIdx - 1 >= _.tokVector.len) {
            return createEofToken();
        }
        return _.tokVector[_.currIdx - 1];
    }

    fn saveState(errors_len: usize): LexerAdapterState {
        return LexerAdapterState{
            currIdx: _.currIdx,
            errorsLen: errors_len,
        };
    }

    fn restoreState(*_, state: LexerAdapterState) {
        _.currIdx = state.currIdx;
    }
}

// ============================================================================
// PerfTracer (mirrors `parse/parser/traits/perf_tracer.ts`)
// ============================================================================

/// Lightweight initialization performance trace entry.
pub struct PerfTraceEntry {
    phase: string = "",
    indent: usize = 0,
}

/// Tracks initialization phases during `performSelfAnalysis`.
pub struct PerfTracer {
    allocator: std.mem.Allocator,
    enabled: bool = false,
    indent: usize = 0,
    entries: std.ArrayListUnmanaged(PerfTraceEntry) = .empty,

    static fn init(allocator: std.mem.Allocator, enabled: bool): PerfTracer {
        return PerfTracer{
            allocator: allocator,
            enabled: enabled,
            indent: 0,
            entries: .empty,
        };
    }

    fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    fn beginPhase(*_, name: string)! {
        if (!_.enabled) return;
        try _.entries.append(_.allocator, PerfTraceEntry{
            phase: name,
            indent: _.indent,
        });
        _.indent += 1;
    }

    fn endPhase(*_) {
        if (!_.enabled) return;
        if (_.indent > 0) _.indent -= 1;
    }
}

// ============================================================================
// ParserRecorder (mirrors `parse/parser/traits/gast_recorder.ts`)
// ============================================================================

/// Manages the GAST recording stack during `performSelfAnalysis()` recording phase.
/// Every DSL call (`CONSUME`, `SUBRULE`, `OPTION`, `OR`, `MANY`, etc.) pushes/appends nodes
/// onto the active container production at the top of `recordingStack`.
pub struct ParserRecorder {
    allocator: std.mem.Allocator,
    recordingPhase: bool = false,
    stack: std.ArrayListUnmanaged(usize) = .empty,

    static fn init(allocator: std.mem.Allocator): ParserRecorder {
        return ParserRecorder{
            allocator: allocator,
            recordingPhase: false,
            stack: .empty,
        };
    }

    fn deinit(*_) {
        _.stack.deinit(_.allocator);
    }

    fn beginRule(*_, model: *GrammarModel, rule_name: string): usize! {
        _.recordingPhase = true;
        _.stack.clearRetainingCapacity();
        const rule_id = try model.createRule(rule_name, []);
        try _.stack.append(_.allocator, rule_id);
        return rule_id;
    }

    fn endRule(*_) {
        _.stack.clearRetainingCapacity();
        _.recordingPhase = false;
    }

    fn currentParent(): usize {
        if (_.stack.items.len == 0) return INVALID_PROD_ID;
        return _.stack.items[_.stack.items.len - 1];
    }

    fn pushContainer(*_, model: *GrammarModel, prod_id: usize)! {
        const parent = _.currentParent();
        if (parent != INVALID_PROD_ID) {
            try model.addChild(parent, prod_id);
        }
        try _.stack.append(_.allocator, prod_id);
    }

    fn popContainer(*_) {
        if (_.stack.items.len > 1) {
            * = _.stack.pop();
        }
    }

    fn recordTerminal(*_, model: *GrammarModel, tok_type: TokenType, idx: usize)! {
        const parent = _.currentParent();
        if (parent == INVALID_PROD_ID) return;
        const tid = try model.createTerminal(tok_type, idx);
        try model.addChild(parent, tid);
    }

    fn recordNonTerminal(*_, model: *GrammarModel, rule_name: string, idx: usize)! {
        const parent = _.currentParent();
        if (parent == INVALID_PROD_ID) return;
        const ntid = try model.createNonTerminal(rule_name, idx);
        try model.addChild(parent, ntid);
    }

    fn beginOption(*_, model: *GrammarModel, idx: usize, opts: OptionMethodOpts)! {
        const oid = try model.createOption([], idx, opts.NAME, opts.MAX_LOOKAHEAD);
        try _.pushContainer(model, oid);
    }

    fn beginMany(*_, model: *GrammarModel, idx: usize, opts: ManyMethodOpts)! {
        const mid = try model.createRepetition([], idx, opts.NAME, opts.MAX_LOOKAHEAD);
        try _.pushContainer(model, mid);
    }

    fn beginManySep(*_, model: *GrammarModel, idx: usize, opts: ManySepMethodOpts)! {
        const msid = try model.createRepetitionWithSeparator([], opts.SEP, idx, opts.NAME, opts.MAX_LOOKAHEAD);
        try _.pushContainer(model, msid);
    }

    fn beginAtLeastOne(*_, model: *GrammarModel, idx: usize, opts: AtLeastOneMethodOpts)! {
        const aid = try model.createRepetitionMandatory([], idx, opts.NAME, opts.MAX_LOOKAHEAD);
        try _.pushContainer(model, aid);
    }

    fn beginAtLeastOneSep(*_, model: *GrammarModel, idx: usize, opts: AtLeastOneSepMethodOpts)! {
        const asid = try model.createRepetitionMandatoryWithSeparator([], opts.SEP, idx, opts.NAME, opts.MAX_LOOKAHEAD);
        try _.pushContainer(model, asid);
    }

    fn beginAlternation(*_, model: *GrammarModel, idx: usize, opts: OrMethodOpts, has_predicates: bool)! {
        const or_id = try model.createAlternation([], idx, opts.IGNORE_AMBIGUITIES, has_predicates, opts.MAX_LOOKAHEAD);
        try _.pushContainer(model, or_id);
    }

    fn beginAlternative(*_, model: *GrammarModel, name: string, ignore_ambiguities: bool)! {
        const alt_id = try model.createAlternative([], name, ignore_ambiguities);
        try _.pushContainer(model, alt_id);
    }
}

// ============================================================================
// Error Recovery Engine Helpers (mirrors `parse/parser/traits/recoverable.ts`)
// ============================================================================

/// Sentinel token type for failed re-sync searches.
pub const IN_RULE_RECOVERY_EXCEPTION: string = "InRuleRecoveryException";

/// Tracks parser runtime call stack, backtracking depth, and re-sync follow sets.
pub struct RecoveryContext {
    allocator: std.mem.Allocator,
    recoveryEnabled: bool = false,
    ruleStack: std.ArrayListUnmanaged(string) = .empty,
    ruleOccurrenceStack: std.ArrayListUnmanaged(usize) = .empty,
    backtrackDepth: usize = 0,
    /// True when the current rule encountered an unrecoverable error and is unwinding to a re-sync point.
    inRuleRecoveryMode: bool = false,
    /// Computed follow sets from `computeAllProdsFollows`.
    reSyncFollows: FollowMap,

    static fn init(allocator: std.mem.Allocator, recovery_enabled: bool): RecoveryContext {
        return RecoveryContext{
            allocator: allocator,
            recoveryEnabled: recovery_enabled,
            ruleStack: .empty,
            ruleOccurrenceStack: .empty,
            backtrackDepth: 0,
            inRuleRecoveryMode: false,
            reSyncFollows: FollowMap.init(allocator),
        };
    }

    fn deinit(*_) {
        _.ruleStack.deinit(_.allocator);
        _.ruleOccurrenceStack.deinit(_.allocator);
        _.reSyncFollows.deinit();
    }

    fn reset(*_) {
        _.ruleStack.clearRetainingCapacity();
        _.ruleOccurrenceStack.clearRetainingCapacity();
        _.backtrackDepth = 0;
        _.inRuleRecoveryMode = false;
    }

    fn pushRule(*_, rule_name: string, occurrence: usize)! {
        try _.ruleStack.append(_.allocator, rule_name);
        try _.ruleOccurrenceStack.append(_.allocator, occurrence);
    }

    fn popRule(*_) {
        if (_.ruleStack.items.len > 0) * = _.ruleStack.pop();
        if (_.ruleOccurrenceStack.items.len > 0) * = _.ruleOccurrenceStack.pop();
    }

    fn currentRuleName(): string {
        if (_.ruleStack.items.len == 0) return "";
        return _.ruleStack.items[_.ruleStack.items.len - 1];
    }

    fn isBackTracking(): bool {
        return _.backtrackDepth > 0;
    }

    /// Captures a snapshot of the current call stack into an `IRecognizerContext`.
    fn captureContext(allocator: std.mem.Allocator): IRecognizerContext! {
        let ctx = IRecognizerContext{
            ruleStack: .empty,
            ruleOccurrenceStack: .empty,
        };
        errdefer ctx.deinit(allocator);
        for (r of _.ruleStack.items) {
            try ctx.ruleStack.append(allocator, r);
        }
        for (o of _.ruleOccurrenceStack.items) {
            try ctx.ruleOccurrenceStack.append(allocator, o);
        }
        return ctx;
    }

    /// Single-token insertion heuristic: checks if `LA(1)` is in the expected follow set
    /// (i.e. inserting a virtual `expected` token allows parsing to continue cleanly).
    fn canRecoverWithSingleTokenInsertion(
        expected_tok_type: TokenType,
        next_token: IToken,
        following_tokens: []const TokenType,
    ): bool {
        if (!_.recoveryEnabled || _.isBackTracking()) return false;
        if (expected_tok_type.tokenTypeIdx == EOF_TOKEN_IDX) return false;
        if (following_tokens.len == 0) return true;
        for (ft of following_tokens) {
            if (tokenMatcher(next_token, ft)) return true;
        }
        return false;
    }

    /// Single-token deletion heuristic: checks if skipping `LA(1)` makes `LA(2)` match `expected_tok_type`.
    fn canRecoverWithSingleTokenDeletion(
        expected_tok_type: TokenType,
        la2_token: IToken,
    ): bool {
        if (!_.recoveryEnabled || _.isBackTracking()) return false;
        if (la2_token.isEOF()) return false;
        return tokenMatcher(la2_token, expected_tok_type);
    }

    /// Synthesizes a virtual inserted token for single-token insertion recovery.
    static fn createVirtualInsertedToken(expected_tok_type: TokenType): IToken {
        return IToken{
            image: "",
            startOffset: INVALID_OFFSET,
            endOffset: INVALID_OFFSET,
            startLine: 0,
            endLine: 0,
            startColumn: 0,
            endColumn: 0,
            tokenTypeIdx: expected_tok_type.tokenTypeIdx,
            tokenTypeName: tokenName(expected_tok_type),
            isInsertedInRecovery: true,
            payload: "",
        };
    }

    /// Computes the set of tokens valid for re-synchronizing the current rule stack.
    fn collectCurrentRuleReSyncSet(allocator: std.mem.Allocator): std.ArrayListUnmanaged(TokenType)! {
        let out: std.ArrayListUnmanaged(TokenType) = .empty;
        errdefer out.deinit(allocator);

        // Walk the active rule stack from top down to find caller follow sets
        let depth = _.ruleStack.items.len;
        while (depth >= 2) : (depth -= 1) {
            const child_rule = _.ruleStack.items[depth - 1];
            const child_occ = _.ruleOccurrenceStack.items[depth - 1];
            const parent_rule = _.ruleStack.items[depth - 2];

            const prefix = try buildBetweenProdsFollowPrefix(allocator, child_rule, child_occ);
            defer { unsafe { allocator.free(prefix); } }
            const full_key = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, parent_rule });
            defer { unsafe { allocator.free(full_key); } }

            const follow_toks = _.reSyncFollows.get(full_key);
            for (t of follow_toks) {
                let exists = false;
                for (e of out.items) {
                    if (e.tokenTypeIdx == t.tokenTypeIdx) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) try out.append(allocator, t);
            }
        }
        return out;
    }

    /// Scans ahead in `lexer_adapter` to find the first token matching any token in `resync_set`.
    /// Returns the matching `TokenType` or `null` if EOF is reached first.
    static fn findReSyncTokenType(
        lexer: *const LexerAdapter,
        resync_set: []const TokenType,
    ): TokenType? {
        let la_k: usize = 1;
        while (true) : (la_k += 1) {
            const tok = lexer.LA(la_k);
            if (tok.isEOF()) return null;
            for (candidate of resync_set) {
                if (tokenMatcher(tok, candidate)) return candidate;
            }
        }
    }

    /// Consumes and collects skipped tokens until `LA(1)` matches `resync_tok_type` or EOF.
    static fn reSyncTo(
        allocator: std.mem.Allocator,
        lexer: *LexerAdapter,
        resync_tok_type: TokenType,
    ): std.ArrayListUnmanaged(IToken)! {
        let skipped: std.ArrayListUnmanaged(IToken) = .empty;
        errdefer skipped.deinit(allocator);

        while (!lexer.isAtEndOfInput()) {
            const next_tok = lexer.LA(1);
            if (tokenMatcher(next_tok, resync_tok_type)) break;
            const consumed = lexer.skipToken();
            try skipped.append(allocator, consumed);
        }
        return skipped;
    }
}
