// Chevrotain LL(k) Lookahead engine: lookahead path calculation, LLkLookaheadStrategy,
// single-token fast path, multi-token LL(k) matcher, and precompiled lookahead cache.
import { strEq } from "cap:ascii";
import {
    TokenType,
    IToken,
    EOF,
    EOF_TOKEN_IDX,
    tokenMatcher,
    tokenStructuredMatcherNoCategories,
    areTokenTypesIntersecting,
} from "./tokens.cp";
import {
    INVALID_PROD_ID,
    ProdKind,
    Production,
    GrammarModel,
    getKeyForAutomaticLookahead,
    METHOD_TYPE_OPTION,
    METHOD_TYPE_ALTERNATION,
    METHOD_TYPE_REPETITION,
    METHOD_TYPE_REPETITION_MANDATORY,
    METHOD_TYPE_REPETITION_WITH_SEP,
    METHOD_TYPE_REPETITION_MANDATORY_WITH_SEP,
} from "./gast.cp";
import {
    TokenPath,
    PathCollection,
    possiblePathsFrom,
    canMatchEmpty,
} from "./grammar_analysis.cp";
const std = @import("std");

/// Default maximum lookahead depth (matches upstream Chevrotain `DEFAULT_PARSER_CONFIG.maxLookahead`).
pub const DEFAULT_MAX_LOOKAHEAD: usize = 3;

/// Lookahead kind discriminator for `getProdType`.
pub enum LookaheadProdType {
    Alternation,
    Option,
    Repetition,
    RepetitionMandatory,
    RepetitionWithSeparator,
    RepetitionMandatoryWithSeparator,
}

/// Maps a GAST `ProdKind` to its `LookaheadProdType` if it requires lookahead.
pub fn getProdType(kind: ProdKind): LookaheadProdType? {
    return switch (kind) {
        .Alternation => .Alternation,
        .Option => .Option,
        .Repetition => .Repetition,
        .RepetitionMandatory => .RepetitionMandatory,
        .RepetitionWithSeparator => .RepetitionWithSeparator,
        .RepetitionMandatoryWithSeparator => .RepetitionMandatoryWithSeparator,
        else => null,
    };
}

/// Maps a GAST `ProdKind` to its numeric method type code for lookahead cache keys.
pub fn prodKindToMethodType(kind: ProdKind): u32 {
    return switch (kind) {
        .Option => METHOD_TYPE_OPTION,
        .Alternation => METHOD_TYPE_ALTERNATION,
        .Repetition => METHOD_TYPE_REPETITION,
        .RepetitionMandatory => METHOD_TYPE_REPETITION_MANDATORY,
        .RepetitionWithSeparator => METHOD_TYPE_REPETITION_WITH_SEP,
        .RepetitionMandatoryWithSeparator => METHOD_TYPE_REPETITION_MANDATORY_WITH_SEP,
        else => 0,
    };
}

// ============================================================================
// Core Lookahead Sequence Matching
// ============================================================================

/// Returns the token at 1-based lookahead offset `how_much` (LA(1) = curr_idx, LA(2) = curr_idx + 1).
/// Returns an EOF token if past the end of `tokens`.
pub fn peekTokenLA(tokens: []const IToken, curr_idx: usize, how_much: usize): IToken {
    if (how_much == 0) {
        if (curr_idx == 0 || curr_idx - 1 >= tokens.len) {
            return IToken{ tokenTypeIdx: EOF_TOKEN_IDX, tokenTypeName: "EOF" };
        }
        return tokens[curr_idx - 1];
    }
    const target = curr_idx + (how_much - 1);
    if (target >= tokens.len) {
        return IToken{ tokenTypeIdx: EOF_TOKEN_IDX, tokenTypeName: "EOF" };
    }
    return tokens[target];
}

/// Checks whether a single lookahead token sequence `seq` matches the token stream
/// starting at `curr_idx`. Supports token category inheritance when `use_categories` is true.
pub fn lookaheadSequenceMatches(
    tokens: []const IToken,
    curr_idx: usize,
    seq: []const TokenType,
    use_categories: bool,
): bool {
    if (seq.len == 0) return true;
    let i: usize = 0;
    while (i < seq.len) : (i += 1) {
        const la_tok = peekTokenLA(tokens, curr_idx, i + 1);
        const expected = seq[i];
        const matched = if (use_categories)
            tokenMatcher(la_tok, expected)
        else
            tokenStructuredMatcherNoCategories(la_tok, expected);
        if (!matched) return false;
    }
    return true;
}

/// Checks whether all paths in a collection have length <= 1 (enabling LL(1) fast path).
pub fn areAllOneTokenLookahead(paths: []const TokenPath): bool {
    for (p of paths) {
        if (p.tokens.items.len > 1) return false;
    }
    return true;
}

/// Checks whether any TokenType in a set of paths is a category parent (`isParent`).
pub fn containsAnyCategory(paths: []const TokenPath): bool {
    for (p of paths) {
        for (t of p.tokens.items) {
            if (t.isParent) return true;
        }
    }
    return false;
}

// ============================================================================
// Compiled Lookahead Matchers (for Optional Productions & OR Alternations)
// ============================================================================

/// Precompiled lookahead matcher for a single alternative or optional production.
/// Supports both LL(1) fast-path matching and general LL(k) multi-token path matching.
pub struct SingleAlternativeLookahead {
    allocator: std.mem.Allocator,
    paths: PathCollection,
    /// True if all paths are length 1 (LL(1) fast path).
    is_single_token: bool = true,
    /// True if any token in paths uses category inheritance.
    has_categories: bool = false,
    /// True if an empty path was present (matches unconditionally as fallback).
    matches_empty: bool = false,
    /// Flat LL(1) token list for fast single-token dispatch.
    single_tokens: std.ArrayListUnmanaged(TokenType) = .empty,

    static fn init(allocator: std.mem.Allocator, paths: PathCollection): SingleAlternativeLookahead! {
        let m = SingleAlternativeLookahead{
            allocator: allocator,
            paths: paths,
            is_single_token: true,
            has_categories: false,
            matches_empty: false,
            single_tokens: .empty,
        };

        m.is_single_token = areAllOneTokenLookahead(m.paths.paths.items);
        m.has_categories = containsAnyCategory(m.paths.paths.items);

        for (p of m.paths.paths.items) {
            if (p.tokens.items.len == 0) {
                m.matches_empty = true;
            } else if (m.is_single_token && p.tokens.items.len == 1) {
                try m.single_tokens.append(allocator, p.tokens.items[0]);
            }
        }
        return m;
    }

    fn deinit(*_) {
        _.paths.deinit();
        _.single_tokens.deinit(_.allocator);
    }

    /// Evaluates whether the current input at `curr_idx` matches this alternative/optional.
    fn matches(tokens: []const IToken, curr_idx: usize): bool {
        if (_.is_single_token && _.single_tokens.items.len > 0) {
            const la1 = peekTokenLA(tokens, curr_idx, 1);
            if (!_.has_categories) {
                for (t of _.single_tokens.items) {
                    if (la1.tokenTypeIdx == t.tokenTypeIdx) return true;
                }
            } else {
                for (t of _.single_tokens.items) {
                    if (tokenMatcher(la1, t)) return true;
                }
            }
            return _.matches_empty;
        }

        for (p of _.paths.paths.items) {
            if (p.tokens.items.len == 0) continue;
            if (lookaheadSequenceMatches(tokens, curr_idx, p.tokens.items, _.has_categories)) {
                return true;
            }
        }
        return _.matches_empty;
    }

    /// Returns the number of distinct lookahead paths.
    fn pathCount(): usize {
        return _.paths.paths.items.len;
    }
}

/// Precompiled lookahead matcher for an `OR` alternation with N alternatives.
pub struct AlternationLookahead {
    allocator: std.mem.Allocator,
    alternatives: std.ArrayListUnmanaged(SingleAlternativeLookahead) = .empty,
    /// Index of an empty (default) alternative if one exists (usually the last).
    empty_alt_idx: usize? = null,
    /// Maximum lookahead k used to build this alternation matcher.
    max_lookahead: usize = DEFAULT_MAX_LOOKAHEAD,

    static fn init(allocator: std.mem.Allocator, max_lookahead: usize): AlternationLookahead {
        return AlternationLookahead{
            allocator: allocator,
            alternatives: .empty,
            empty_alt_idx: null,
            max_lookahead: max_lookahead,
        };
    }

    fn deinit(*_) {
        for (*alt of _.alternatives.items) {
            alt.deinit();
        }
        _.alternatives.deinit(_.allocator);
    }

    /// Evaluates alternatives in order and returns the 0-based index of the first matching
    /// alternative, or `null` if no alternative matches (triggering `NoViableAltException`).
    fn chooseAlternative(tokens: []const IToken, curr_idx: usize): usize? {
        let i: usize = 0;
        while (i < _.alternatives.items.len) : (i += 1) {
            // Defer empty alternative until all non-empty alternatives have been checked
            if (empty_idx := _.empty_alt_idx) {
                if (i == empty_idx) continue;
            }
            if (_.alternatives.items[i].matches(tokens, curr_idx)) {
                return i;
            }
        }
        return _.empty_alt_idx;
    }

    /// Evaluates alternatives with optional per-alternative gate flags (`gates[i] == false` skips alt `i`).
    fn chooseAlternativeWithGates(
        tokens: []const IToken,
        curr_idx: usize,
        gates: []const bool,
    ): usize? {
        let i: usize = 0;
        while (i < _.alternatives.items.len) : (i += 1) {
            if (i < gates.len && !gates[i]) continue;
            if (empty_idx := _.empty_alt_idx) {
                if (i == empty_idx) continue;
            }
            if (_.alternatives.items[i].matches(tokens, curr_idx)) {
                return i;
            }
        }
        if (empty_idx := _.empty_alt_idx) {
            if (empty_idx >= gates.len || gates[empty_idx]) {
                return empty_idx;
            }
        }
        return null;
    }
}

// ============================================================================
// Lookahead Path Computation Functions (mirrors `parse/grammar/lookahead.ts`)
// ============================================================================

/// Computes all lookahead paths for an optional/repetition production (`OPTION`, `MANY`,
/// `AT_LEAST_ONE`, `MANY_SEP`, `AT_LEAST_ONE_SEP`).
pub fn getLookaheadPathsForOptionalProd(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    max_lookahead: usize,
): PathCollection! {
    if (prod_id >= model.nodes.items.len) {
        return PathCollection.init(allocator);
    }
    const prod = model.nodes.items[prod_id];
    const k = if (prod.maxLookahead > 0) prod.maxLookahead else max_lookahead;
    return try possiblePathsFrom(allocator, model, prod.definition.items, k);
}

/// Computes lookahead paths for every alternative in an `Alternation` (`OR`) production.
pub fn getLookaheadPathsForOr(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    alternation_id: usize,
    max_lookahead: usize,
): std.ArrayListUnmanaged(PathCollection)! {
    let result: std.ArrayListUnmanaged(PathCollection) = .empty;
    errdefer {
        for (*pc of result.items) pc.deinit();
        result.deinit(allocator);
    }

    if (alternation_id >= model.nodes.items.len) return result;
    const prod = model.nodes.items[alternation_id];
    const k = if (prod.maxLookahead > 0) prod.maxLookahead else max_lookahead;

    for (alt_id of prod.definition.items) {
        if (alt_id >= model.nodes.items.len) {
            try result.append(allocator, PathCollection.init(allocator));
            continue;
        }
        const alt = model.nodes.items[alt_id];
        const paths = try possiblePathsFrom(allocator, model, alt.definition.items, k);
        try result.append(allocator, paths);
    }
    return result;
}

/// Unified entry point matching upstream `getLookaheadPaths({ occurrence, prodType, rule, maxLookahead })`.
pub fn getLookaheadPaths(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    rule_id: usize,
    prod_type: LookaheadProdType,
    occurrence: usize,
    max_lookahead: usize,
): std.ArrayListUnmanaged(PathCollection)! {
    const target_kind: ProdKind = switch (prod_type) {
        .Alternation => .Alternation,
        .Option => .Option,
        .Repetition => .Repetition,
        .RepetitionMandatory => .RepetitionMandatory,
        .RepetitionWithSeparator => .RepetitionWithSeparator,
        .RepetitionMandatoryWithSeparator => .RepetitionMandatoryWithSeparator,
    };

    const found_id = findProductionByKindAndIdx(model, rule_id, target_kind, occurrence);
    if (found_id == INVALID_PROD_ID) {
        return .{};
    }

    if (target_kind == .Alternation) {
        return try getLookaheadPathsForOr(allocator, model, found_id, max_lookahead);
    }

    let list: std.ArrayListUnmanaged(PathCollection) = .empty;
    errdefer {
        for (*pc of list.items) pc.deinit();
        list.deinit(allocator);
    }
    const paths = try getLookaheadPathsForOptionalProd(allocator, model, found_id, max_lookahead);
    try list.append(allocator, paths);
    return list;
}

/// Recursively locates a production with matching `kind` and `idx` inside `root_id`.
pub fn findProductionByKindAndIdx(
    model: *const GrammarModel,
    root_id: usize,
    target_kind: ProdKind,
    target_idx: usize,
): usize {
    if (root_id >= model.nodes.items.len) return INVALID_PROD_ID;
    const prod = model.nodes.items[root_id];
    if (prod.kind == target_kind && prod.idx == target_idx) {
        return root_id;
    }
    for (cid of prod.definition.items) {
        const found = findProductionByKindAndIdx(model, cid, target_kind, target_idx);
        if (found != INVALID_PROD_ID) return found;
    }
    return INVALID_PROD_ID;
}

/// Builds a `SingleAlternativeLookahead` from a `PathCollection` (mirrors `buildSingleAlternativeLookaheadFunction`).
pub fn buildSingleAlternativeLookaheadFunction(
    allocator: std.mem.Allocator,
    paths: PathCollection,
): SingleAlternativeLookahead! {
    return try SingleAlternativeLookahead.init(allocator, paths);
}

/// Builds a `SingleAlternativeLookahead` for an optional/repetition production
/// (mirrors `buildLookaheadFuncForOptionalProd`).
pub fn buildLookaheadFuncForOptionalProd(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    max_lookahead: usize,
): SingleAlternativeLookahead! {
    // Check if the minimum k=1 is sufficient; otherwise expand up to max_lookahead
    const paths = try getLookaheadPathsForOptionalProd(allocator, model, prod_id, max_lookahead);
    return try SingleAlternativeLookahead.init(allocator, paths);
}

/// Determines the smallest lookahead depth `1..=max_lookahead` that uniquely disambiguates
/// all alternatives of an `OR` alternation (minimizing runtime lookahead cost!).
pub fn findMinimalDisambiguatingK(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    alternation_id: usize,
    max_lookahead: usize,
): usize! {
    const cap_k = if (max_lookahead == 0) 1 else max_lookahead;
    let k: usize = 1;
    while (k <= cap_k) : (k += 1) {
        let alt_paths = try getLookaheadPathsForOr(allocator, model, alternation_id, k);
        defer {
            for (*pc of alt_paths.items) pc.deinit();
            alt_paths.deinit(allocator);
        }

        let has_overlap = false;
        let i: usize = 0;
        while (i < alt_paths.items.len && !has_overlap) : (i += 1) {
            let j = i + 1;
            while (j < alt_paths.items.len && !has_overlap) : (j += 1) {
                for (p1 of alt_paths.items[i].paths.items) {
                    if (p1.tokens.items.len == 0) continue;
                    for (p2 of alt_paths.items[j].paths.items) {
                        if (p2.tokens.items.len == 0) continue;
                        if (p1.intersects(&p2)) {
                            has_overlap = true;
                            break;
                        }
                    }
                    if (has_overlap) break;
                }
            }
        }
        if (!has_overlap) return k;
    }
    return cap_k;
}

/// Builds an `AlternationLookahead` for an `OR` production (mirrors `buildLookaheadFuncForOr`).
pub fn buildLookaheadFuncForOr(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    alternation_id: usize,
    max_lookahead: usize,
): AlternationLookahead! {
    const prod = model.nodes.items[alternation_id];
    const effective_max = if (prod.maxLookahead > 0) prod.maxLookahead else max_lookahead;
    const chosen_k = try findMinimalDisambiguatingK(allocator, model, alternation_id, effective_max);

    let result = AlternationLookahead.init(allocator, chosen_k);
    errdefer result.deinit();

    let alt_paths = try getLookaheadPathsForOr(allocator, model, alternation_id, chosen_k);
    // Transfer ownership of each PathCollection into SingleAlternativeLookahead
    errdefer {
        for (*pc of alt_paths.items) pc.deinit();
        alt_paths.deinit(allocator);
    }

    let i: usize = 0;
    while (i < alt_paths.items.len) : (i += 1) {
        const alt_id = prod.definition.items[i];
        const is_empty_alt = alt_id < model.nodes.items.len && model.nodes.items[alt_id].definition.items.len == 0;
        if (is_empty_alt) {
            result.empty_alt_idx = i;
        }
        // Move PathCollection by taking its internal list
        let moved_pc = PathCollection{
            allocator: allocator,
            paths: alt_paths.items[i].paths,
        };
        alt_paths.items[i].paths = .empty;
        const single = try SingleAlternativeLookahead.init(allocator, moved_pc);
        try result.alternatives.append(allocator, single);
    }
    alt_paths.deinit(allocator);
    return result;
}

// ============================================================================
// LLkLookaheadStrategy & Precompiled Lookahead Cache
// ============================================================================

/// Configuration & strategy object matching upstream `LLkLookaheadStrategy`.
pub struct LLkLookaheadStrategy {
    maxLookahead: usize = DEFAULT_MAX_LOOKAHEAD,
    logging: bool = false,

    static fn init(max_lookahead: usize): LLkLookaheadStrategy {
        return LLkLookaheadStrategy{
            maxLookahead: if (max_lookahead == 0) DEFAULT_MAX_LOOKAHEAD else max_lookahead,
            logging: false,
        };
    }

    fn buildLookaheadForAlternation(
        allocator: std.mem.Allocator,
        model: *const GrammarModel,
        alternation_id: usize,
    ): AlternationLookahead! {
        return try buildLookaheadFuncForOr(allocator, model, alternation_id, _.maxLookahead);
    }

    fn buildLookaheadForOptional(
        allocator: std.mem.Allocator,
        model: *const GrammarModel,
        prod_id: usize,
    ): SingleAlternativeLookahead! {
        return try buildLookaheadFuncForOptionalProd(allocator, model, prod_id, _.maxLookahead);
    }
}

/// Entry for a cached optional/repetition lookahead matcher.
pub struct OptionalLookaheadEntry {
    key: u64 = 0,
    matcher: SingleAlternativeLookahead,
}

/// Entry for a cached alternation lookahead matcher.
pub struct AlternationLookaheadEntry {
    key: u64 = 0,
    matcher: AlternationLookahead,
}

/// Precompiled lookahead table built during `performSelfAnalysis()` and queried during parsing.
pub struct LookaheadCache {
    allocator: std.mem.Allocator,
    optionals: std.ArrayListUnmanaged(OptionalLookaheadEntry) = .empty,
    alternations: std.ArrayListUnmanaged(AlternationLookaheadEntry) = .empty,

    static fn init(allocator: std.mem.Allocator): LookaheadCache {
        return LookaheadCache{
            allocator: allocator,
            optionals: .empty,
            alternations: .empty,
        };
    }

    fn deinit(*_) {
        for (*e of _.optionals.items) {
            e.matcher.deinit();
        }
        _.optionals.deinit(_.allocator);
        for (*a of _.alternations.items) {
            a.matcher.deinit();
        }
        _.alternations.deinit(_.allocator);
    }

    fn clear(*_) {
        for (*e of _.optionals.items) {
            e.matcher.deinit();
        }
        _.optionals.clearRetainingCapacity();
        for (*a of _.alternations.items) {
            a.matcher.deinit();
        }
        _.alternations.clearRetainingCapacity();
    }

    /// Precompiles lookahead matchers for all decision points in `model`.
    fn buildFromGrammar(
        *_,
        model: *const GrammarModel,
        strategy: LLkLookaheadStrategy,
    )! {
        _.clear();
        let rule_idx: u32 = 0;
        for (rid of model.rules.items) {
            try _.buildNodeRecursive(model, rid, rule_idx, strategy);
            rule_idx += 1;
        }
    }

    fn buildNodeRecursive(
        *_,
        model: *const GrammarModel,
        prod_id: usize,
        rule_idx: u32,
        strategy: LLkLookaheadStrategy,
    )! {
        if (prod_id >= model.nodes.items.len) return;
        const prod = model.nodes.items[prod_id];

        switch (prod.kind) {
            .Alternation => {
                const key = getKeyForAutomaticLookahead(rule_idx, prodKindToMethodType(prod.kind), prod.idx);
                const matcher = try strategy.buildLookaheadForAlternation(_.allocator, model, prod_id);
                try _.alternations.append(_.allocator, AlternationLookaheadEntry{
                    key: key,
                    matcher: matcher,
                });
            },
            .Option => {
                const key = getKeyForAutomaticLookahead(rule_idx, prodKindToMethodType(prod.kind), prod.idx);
                const matcher = try strategy.buildLookaheadForOptional(_.allocator, model, prod_id);
                try _.optionals.append(_.allocator, OptionalLookaheadEntry{
                    key: key,
                    matcher: matcher,
                });
            },
            .Repetition => {
                const key = getKeyForAutomaticLookahead(rule_idx, prodKindToMethodType(prod.kind), prod.idx);
                const matcher = try strategy.buildLookaheadForOptional(_.allocator, model, prod_id);
                try _.optionals.append(_.allocator, OptionalLookaheadEntry{
                    key: key,
                    matcher: matcher,
                });
            },
            .RepetitionMandatory => {
                const key = getKeyForAutomaticLookahead(rule_idx, prodKindToMethodType(prod.kind), prod.idx);
                const matcher = try strategy.buildLookaheadForOptional(_.allocator, model, prod_id);
                try _.optionals.append(_.allocator, OptionalLookaheadEntry{
                    key: key,
                    matcher: matcher,
                });
            },
            .RepetitionWithSeparator => {
                const key = getKeyForAutomaticLookahead(rule_idx, prodKindToMethodType(prod.kind), prod.idx);
                const matcher = try strategy.buildLookaheadForOptional(_.allocator, model, prod_id);
                try _.optionals.append(_.allocator, OptionalLookaheadEntry{
                    key: key,
                    matcher: matcher,
                });
            },
            .RepetitionMandatoryWithSeparator => {
                const key = getKeyForAutomaticLookahead(rule_idx, prodKindToMethodType(prod.kind), prod.idx);
                const matcher = try strategy.buildLookaheadForOptional(_.allocator, model, prod_id);
                try _.optionals.append(_.allocator, OptionalLookaheadEntry{
                    key: key,
                    matcher: matcher,
                });
            },
            else => {},
        }

        for (cid of prod.definition.items) {
            try _.buildNodeRecursive(model, cid, rule_idx, strategy);
        }
    }

    /// Looks up the index of a precompiled optional/repetition matcher by key.
    fn findOptionalIndex(key: u64): usize? {
        let i: usize = 0;
        while (i < _.optionals.items.len) : (i += 1) {
            if (_.optionals.items[i].key == key) return i;
        }
        return null;
    }

    /// Looks up the index of a precompiled alternation matcher by key.
    fn findAlternationIndex(key: u64): usize? {
        let i: usize = 0;
        while (i < _.alternations.items.len) : (i += 1) {
            if (_.alternations.items[i].key == key) return i;
        }
        return null;
    }

    /// Evaluates a cached optional/repetition lookahead matcher by key.
    fn matchesOptional(key: u64, tokens: []const IToken, curr_idx: usize): bool {
        if (idx := _.findOptionalIndex(key)) {
            return _.optionals.items[idx].matcher.matches(tokens, curr_idx);
        }
        return false;
    }

    /// Evaluates a cached alternation lookahead matcher by key.
    fn chooseAlternation(key: u64, tokens: []const IToken, curr_idx: usize): usize? {
        if (idx := _.findAlternationIndex(key)) {
            return _.alternations.items[idx].matcher.chooseAlternative(tokens, curr_idx);
        }
        return null;
    }

    /// Evaluates a cached alternation lookahead matcher with per-alternative gate flags.
    fn chooseAlternationWithGates(
        key: u64,
        tokens: []const IToken,
        curr_idx: usize,
        gates: []const bool,
    ): usize? {
        if (idx := _.findAlternationIndex(key)) {
            return _.alternations.items[idx].matcher.chooseAlternativeWithGates(tokens, curr_idx, gates);
        }
        return null;
    }
}
