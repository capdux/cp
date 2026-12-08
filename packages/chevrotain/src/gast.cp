// Chevrotain Grammar AST (GAST): production nodes, grammar model, visitor, resolver, and JSON serializer.
import { strEq } from "cap:ascii";
import { TokenType, EOF, tokenLabel, tokenName } from "./tokens.cp";
const std = @import("std");

/// Separator used in follow-set keys (matches upstream `constants.ts`).
pub const IN: string = "_~IN~_";

/// Invalid / unresolved production ID sentinel.
pub const INVALID_PROD_ID: usize = std.math.maxInt(usize);

/// Production node kind discriminator.
pub enum ProdKind {
    Rule,
    Terminal,
    NonTerminal,
    Alternation,
    Alternative,
    Option,
    Repetition,
    RepetitionMandatory,
    RepetitionWithSeparator,
    RepetitionMandatoryWithSeparator,
}

/// Unified Grammar AST node stored inside `GrammarModel`.
pub struct Production {
    id: usize = INVALID_PROD_ID,
    kind: ProdKind = .Alternative,
    /// Rule name (for Rule) or referenced rule name (for NonTerminal) or optional label.
    name: string = "",
    /// Occurrence index (1-based for DSL calls like CONSUME1..9, OR1..9, etc.).
    idx: usize = 1,
    /// Terminal token type (for Terminal) or separator token type (for *_WithSeparator).
    terminalType: TokenType = EOF,
    /// Separator token type for RepetitionWithSeparator / RepetitionMandatoryWithSeparator.
    separator: TokenType = EOF,
    /// Resolved target Rule ProdId for NonTerminal nodes.
    referencedRuleId: usize = INVALID_PROD_ID,
    /// Optional explicit maxLookahead override (0 = inherit parser default).
    maxLookahead: usize = 0,
    /// True if an Alternation has an explicit `IGNORE_AMBIGUITIES` flag.
    ignoreAmbiguities: bool = false,
    /// True if an Alternation has explicit predicate gates (`hasPredicates`).
    hasPredicates: bool = false,
    /// Child production IDs (definition sequence or alternation branches).
    definition: std.ArrayListUnmanaged(usize) = .empty,
    /// Optional original rule name for diagnostics.
    orgText: string = "",

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.definition.deinit(allocator);
    }

    fn isOptional(): bool {
        return switch (_.kind) {
            .Option => true,
            .Repetition => true,
            .RepetitionWithSeparator => true,
            else => false,
        };
    }

    fn isSequence(): bool {
        return switch (_.kind) {
            .Rule => true,
            .Alternative => true,
            .Option => true,
            .Repetition => true,
            .RepetitionMandatory => true,
            .RepetitionWithSeparator => true,
            .RepetitionMandatoryWithSeparator => true,
            else => false,
        };
    }

    fn isBranching(): bool {
        return _.kind == .Alternation;
    }

    fn dslName(): string {
        return getProductionDslName(_.kind);
    }
}

/// Returns the Chevrotain DSL method name corresponding to a production kind.
pub fn getProductionDslName(kind: ProdKind): string {
    return switch (kind) {
        .Rule => "RULE",
        .Terminal => "CONSUME",
        .NonTerminal => "SUBRULE",
        .Alternation => "OR",
        .Alternative => "ALT",
        .Option => "OPTION",
        .Repetition => "MANY",
        .RepetitionMandatory => "AT_LEAST_ONE",
        .RepetitionWithSeparator => "MANY_SEP",
        .RepetitionMandatoryWithSeparator => "AT_LEAST_ONE_SEP",
    };
}

/// Returns the serialized GAST type tag string matching `@chevrotain/gast`.
pub fn getProductionTypeName(kind: ProdKind): string {
    return switch (kind) {
        .Rule => "Rule",
        .Terminal => "Terminal",
        .NonTerminal => "NonTerminal",
        .Alternation => "Alternation",
        .Alternative => "Alternative",
        .Option => "Option",
        .Repetition => "Repetition",
        .RepetitionMandatory => "RepetitionMandatory",
        .RepetitionWithSeparator => "RepetitionWithSeparator",
        .RepetitionMandatoryWithSeparator => "RepetitionMandatoryWithSeparator",
    };
}

/// Predicate helpers matching upstream `@chevrotain/gast`.
pub fn isOptionalProd(prod: Production): bool {
    return prod.isOptional();
}

pub fn isSequenceProd(prod: Production): bool {
    return prod.isSequence();
}

pub fn isBranchingProd(prod: Production): bool {
    return prod.isBranching();
}

pub fn isTerminalProd(prod: Production): bool {
    return prod.kind == .Terminal;
}

pub fn isNonTerminalProd(prod: Production): bool {
    return prod.kind == .NonTerminal;
}

// ============================================================================
// Typed GAST Wrapper Descriptors (matching upstream class names)
// ============================================================================

pub struct Rule {
    id: usize = INVALID_PROD_ID,
    name: string = "",
    orgText: string = "",
}

pub struct Terminal {
    id: usize = INVALID_PROD_ID,
    terminalType: TokenType = EOF,
    idx: usize = 1,
}

pub struct NonTerminal {
    id: usize = INVALID_PROD_ID,
    nonTerminalName: string = "",
    referencedRuleId: usize = INVALID_PROD_ID,
    idx: usize = 1,
}

pub struct Alternation {
    id: usize = INVALID_PROD_ID,
    idx: usize = 1,
    ignoreAmbiguities: bool = false,
    hasPredicates: bool = false,
    maxLookahead: usize = 0,
}

pub struct Alternative {
    id: usize = INVALID_PROD_ID,
    name: string = "",
    ignoreAmbiguities: bool = false,
}

pub struct Option {
    id: usize = INVALID_PROD_ID,
    idx: usize = 1,
    name: string = "",
    maxLookahead: usize = 0,
}

pub struct Repetition {
    id: usize = INVALID_PROD_ID,
    idx: usize = 1,
    name: string = "",
    maxLookahead: usize = 0,
}

pub struct RepetitionMandatory {
    id: usize = INVALID_PROD_ID,
    idx: usize = 1,
    name: string = "",
    maxLookahead: usize = 0,
}

pub struct RepetitionWithSeparator {
    id: usize = INVALID_PROD_ID,
    idx: usize = 1,
    separator: TokenType = EOF,
    name: string = "",
    maxLookahead: usize = 0,
}

pub struct RepetitionMandatoryWithSeparator {
    id: usize = INVALID_PROD_ID,
    idx: usize = 1,
    separator: TokenType = EOF,
    name: string = "",
    maxLookahead: usize = 0,
}

// ============================================================================
// GrammarModel: Arena-backed GAST Container & Builder
// ============================================================================

/// Error produced when resolving NonTerminal references inside a grammar.
pub struct GrammarResolveError {
    message: string = "",
    rule_name: string = "",
    missing_ref_name: string = "",
    prod_id: usize = INVALID_PROD_ID,
}

/// Arena-backed Grammar AST container holding all productions and top-level rules.
pub struct GrammarModel {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(Production) = .empty,
    rules: std.ArrayListUnmanaged(usize) = .empty,

    static fn init(allocator: std.mem.Allocator): GrammarModel {
        return GrammarModel{
            allocator: allocator,
            nodes: .empty,
            rules: .empty,
        };
    }

    fn deinit(*_) {
        for (*n of _.nodes.items) {
            n.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
        _.rules.deinit(_.allocator);
    }

    fn clear(*_) {
        for (*n of _.nodes.items) {
            n.deinit(_.allocator);
        }
        _.nodes.clearRetainingCapacity();
        _.rules.clearRetainingCapacity();
    }

    fn allocNode(*_, prod: Production): usize! {
        const id = _.nodes.items.len;
        try _.nodes.append(_.allocator, prod);
        _.nodes.items[id].id = id;
        return id;
    }

    fn get(id: usize): Production? {
        if (id >= _.nodes.items.len) return null;
        return _.nodes.items[id];
    }

    fn getPtr(*_, id: usize): *Production? {
        if (id >= _.nodes.items.len) return null;
        return &_.nodes.items[id];
    }

    fn addChild(*_, parent_id: usize, child_id: usize)! {
        if (parent_id >= _.nodes.items.len) return;
        try _.nodes.items[parent_id].definition.append(_.allocator, child_id);
    }

    fn setChildren(*_, parent_id: usize, children: []const usize)! {
        if (parent_id >= _.nodes.items.len) return;
        _.nodes.items[parent_id].definition.clearRetainingCapacity();
        for (c of children) {
            try _.nodes.items[parent_id].definition.append(_.allocator, c);
        }
    }

    /// Creates a top-level Rule production and registers it in `rules`.
    fn createRule(*_, name: string, children: []const usize): usize! {
        const id = try _.allocNode(Production{
            kind: .Rule,
            name: name,
            idx: 1,
        });
        for (c of children) {
            try _.nodes.items[id].definition.append(_.allocator, c);
        }
        try _.rules.append(_.allocator, id);
        return id;
    }

    /// Creates a Terminal production.
    fn createTerminal(*_, tok_type: TokenType, idx: usize): usize! {
        return try _.allocNode(Production{
            kind: .Terminal,
            name: tok_type.name,
            terminalType: tok_type,
            idx: idx,
        });
    }

    /// Creates a NonTerminal production referencing `rule_name`.
    fn createNonTerminal(*_, rule_name: string, idx: usize): usize! {
        return try _.allocNode(Production{
            kind: .NonTerminal,
            name: rule_name,
            idx: idx,
            referencedRuleId: INVALID_PROD_ID,
        });
    }

    /// Creates an Alternation (`OR`) production whose children are `Alternative` nodes.
    fn createAlternation(
        *_,
        alternatives: []const usize,
        idx: usize,
        ignore_ambiguities: bool,
        has_predicates: bool,
        max_lookahead: usize,
    ): usize! {
        const id = try _.allocNode(Production{
            kind: .Alternation,
            idx: idx,
            ignoreAmbiguities: ignore_ambiguities,
            hasPredicates: has_predicates,
            maxLookahead: max_lookahead,
        });
        for (alt_id of alternatives) {
            try _.nodes.items[id].definition.append(_.allocator, alt_id);
        }
        return id;
    }

    /// Creates an Alternative branch production.
    fn createAlternative(*_, children: []const usize, name: string, ignore_ambiguities: bool): usize! {
        const id = try _.allocNode(Production{
            kind: .Alternative,
            name: name,
            ignoreAmbiguities: ignore_ambiguities,
        });
        for (c of children) {
            try _.nodes.items[id].definition.append(_.allocator, c);
        }
        return id;
    }

    /// Creates an Option (`OPTION`) production.
    fn createOption(*_, children: []const usize, idx: usize, name: string, max_lookahead: usize): usize! {
        const id = try _.allocNode(Production{
            kind: .Option,
            idx: idx,
            name: name,
            maxLookahead: max_lookahead,
        });
        for (c of children) {
            try _.nodes.items[id].definition.append(_.allocator, c);
        }
        return id;
    }

    /// Creates a Repetition (`MANY`) production.
    fn createRepetition(*_, children: []const usize, idx: usize, name: string, max_lookahead: usize): usize! {
        const id = try _.allocNode(Production{
            kind: .Repetition,
            idx: idx,
            name: name,
            maxLookahead: max_lookahead,
        });
        for (c of children) {
            try _.nodes.items[id].definition.append(_.allocator, c);
        }
        return id;
    }

    /// Creates a RepetitionMandatory (`AT_LEAST_ONE`) production.
    fn createRepetitionMandatory(*_, children: []const usize, idx: usize, name: string, max_lookahead: usize): usize! {
        const id = try _.allocNode(Production{
            kind: .RepetitionMandatory,
            idx: idx,
            name: name,
            maxLookahead: max_lookahead,
        });
        for (c of children) {
            try _.nodes.items[id].definition.append(_.allocator, c);
        }
        return id;
    }

    /// Creates a RepetitionWithSeparator (`MANY_SEP`) production.
    fn createRepetitionWithSeparator(
        *_,
        children: []const usize,
        separator: TokenType,
        idx: usize,
        name: string,
        max_lookahead: usize,
    ): usize! {
        const id = try _.allocNode(Production{
            kind: .RepetitionWithSeparator,
            separator: separator,
            idx: idx,
            name: name,
            maxLookahead: max_lookahead,
        });
        for (c of children) {
            try _.nodes.items[id].definition.append(_.allocator, c);
        }
        return id;
    }

    /// Creates a RepetitionMandatoryWithSeparator (`AT_LEAST_ONE_SEP`) production.
    fn createRepetitionMandatoryWithSeparator(
        *_,
        children: []const usize,
        separator: TokenType,
        idx: usize,
        name: string,
        max_lookahead: usize,
    ): usize! {
        const id = try _.allocNode(Production{
            kind: .RepetitionMandatoryWithSeparator,
            separator: separator,
            idx: idx,
            name: name,
            maxLookahead: max_lookahead,
        });
        for (c of children) {
            try _.nodes.items[id].definition.append(_.allocator, c);
        }
        return id;
    }

    /// Looks up a top-level Rule ID by name.
    fn findRuleByName(rule_name: string): usize? {
        for (rid of _.rules.items) {
            if (rid < _.nodes.items.len && strEq(_.nodes.items[rid].name, rule_name)) {
                return rid;
            }
        }
        return null;
    }

    /// Returns the slice of all top-level rule IDs.
    fn ruleIds(): []const usize {
        return _.rules.items;
    }
}

// ============================================================================
// GAST Visitor
// ============================================================================

/// Callback hook type for `GAstVisitor`.
pub type GastVisitCallback = fn (model: *const GrammarModel, prod: Production, ctx: *!?);

/// Visitor over a `GrammarModel` matching upstream `GAstVisitor`.
pub struct GAstVisitor {
    ctx: *!? = null,
    onRule: GastVisitCallback? = null,
    onTerminal: GastVisitCallback? = null,
    onNonTerminal: GastVisitCallback? = null,
    onAlternation: GastVisitCallback? = null,
    onAlternative: GastVisitCallback? = null,
    onOption: GastVisitCallback? = null,
    onRepetition: GastVisitCallback? = null,
    onRepetitionMandatory: GastVisitCallback? = null,
    onRepetitionWithSeparator: GastVisitCallback? = null,
    onRepetitionMandatoryWithSeparator: GastVisitCallback? = null,

    /// Visits `prod_id` and recursively traverses its children in pre-order.
    fn visit(model: *const GrammarModel, prod_id: usize) {
        if (prod_id >= model.nodes.items.len) return;
        const prod = model.nodes.items[prod_id];

        switch (prod.kind) {
            .Rule => {
                if (cb := _.onRule) cb(model, prod, _.ctx);
            },
            .Terminal => {
                if (cb := _.onTerminal) cb(model, prod, _.ctx);
                return;
            },
            .NonTerminal => {
                if (cb := _.onNonTerminal) cb(model, prod, _.ctx);
                return;
            },
            .Alternation => {
                if (cb := _.onAlternation) cb(model, prod, _.ctx);
            },
            .Alternative => {
                if (cb := _.onAlternative) cb(model, prod, _.ctx);
            },
            .Option => {
                if (cb := _.onOption) cb(model, prod, _.ctx);
            },
            .Repetition => {
                if (cb := _.onRepetition) cb(model, prod, _.ctx);
            },
            .RepetitionMandatory => {
                if (cb := _.onRepetitionMandatory) cb(model, prod, _.ctx);
            },
            .RepetitionWithSeparator => {
                if (cb := _.onRepetitionWithSeparator) cb(model, prod, _.ctx);
            },
            .RepetitionMandatoryWithSeparator => {
                if (cb := _.onRepetitionMandatoryWithSeparator) cb(model, prod, _.ctx);
            },
        }

        for (child_id of prod.definition.items) {
            _.visit(model, child_id);
        }
    }

    /// Visits all top-level rules in `model`.
    fn visitGrammar(model: *const GrammarModel) {
        for (rid of model.rules.items) {
            _.visit(model, rid);
        }
    }
}

// ============================================================================
// Grammar Resolution & Occurrence Index Assignment
// ============================================================================

/// Resolves all `NonTerminal` nodes in `model` so their `referencedRuleId` points to the
/// corresponding top-level `Rule`. Returns any unresolved-rule errors.
pub fn resolveGrammar(
    allocator: std.mem.Allocator,
    model: *GrammarModel,
): ([]GrammarResolveError)! {
    let errs: std.ArrayListUnmanaged(GrammarResolveError) = .empty;
    errdefer errs.deinit(allocator);

    for (rid of model.rules.items) {
        const rule_name = model.nodes.items[rid].name;
        try resolveSubtree(allocator, model, rid, rule_name, *errs);
    }

    return try errs.toOwnedSlice(allocator);
}

fn resolveSubtree(
    allocator: std.mem.Allocator,
    model: *GrammarModel,
    prod_id: usize,
    enclosing_rule_name: string,
    errs: *std.ArrayListUnmanaged(GrammarResolveError),
)! {
    if (prod_id >= model.nodes.items.len) return;
    const kind = model.nodes.items[prod_id].kind;
    if (kind == .NonTerminal) {
        const target_name = model.nodes.items[prod_id].name;
        if (target_id := model.findRuleByName(target_name)) {
            model.nodes.items[prod_id].referencedRuleId = target_id;
        } else {
            model.nodes.items[prod_id].referencedRuleId = INVALID_PROD_ID;
            try errs.append(allocator, GrammarResolveError{
                message: "Invalid grammar: NonTerminal references an undefined rule",
                rule_name: enclosing_rule_name,
                missing_ref_name: target_name,
                prod_id: prod_id,
            });
        }
        return;
    }

    const child_count = model.nodes.items[prod_id].definition.items.len;
    let i: usize = 0;
    while (i < child_count) : (i += 1) {
        const child_id = model.nodes.items[prod_id].definition.items[i];
        try resolveSubtree(allocator, model, child_id, enclosing_rule_name, errs);
    }
}

/// Automatically assigns sequential 1-based occurrence indices (`idx`) to productions within
/// each rule (useful for manually constructed GASTs where `idx` was left at 0).
pub fn assignOccurrenceIndices(model: *GrammarModel) {
    for (rid of model.rules.items) {
        let counters = OccurrenceCounters{};
        assignIndicesInNode(model, rid, *counters);
    }
}

struct OccurrenceCounters {
    option_idx: usize = 0,
    or_idx: usize = 0,
    many_idx: usize = 0,
    at_least_one_idx: usize = 0,
    many_sep_idx: usize = 0,
    at_least_one_sep_idx: usize = 0,
    term_keys: [128]u32 = [0; 128],
    term_counts: [128]usize = [0; 128],
    term_len: usize = 0,
    sub_names: [128]string = [""; 128],
    sub_counts: [128]usize = [0; 128],
    sub_len: usize = 0,

    fn nextTerminal(*_, tok_idx: u32): usize {
        let i: usize = 0;
        while (i < _.term_len) : (i += 1) {
            if (_.term_keys[i] == tok_idx) {
                _.term_counts[i] += 1;
                return _.term_counts[i];
            }
        }
        if (_.term_len < 128) {
            _.term_keys[_.term_len] = tok_idx;
            _.term_counts[_.term_len] = 1;
            _.term_len += 1;
        }
        return 1;
    }

    fn nextNonTerminal(*_, name: string): usize {
        let i: usize = 0;
        while (i < _.sub_len) : (i += 1) {
            if (strEq(_.sub_names[i], name)) {
                _.sub_counts[i] += 1;
                return _.sub_counts[i];
            }
        }
        if (_.sub_len < 128) {
            _.sub_names[_.sub_len] = name;
            _.sub_counts[_.sub_len] = 1;
            _.sub_len += 1;
        }
        return 1;
    }
}

fn assignIndicesInNode(model: *GrammarModel, prod_id: usize, counters: *OccurrenceCounters) {
    if (prod_id >= model.nodes.items.len) return;
    const kind = model.nodes.items[prod_id].kind;
    switch (kind) {
        .Terminal => {
            if (model.nodes.items[prod_id].idx == 0) {
                model.nodes.items[prod_id].idx = counters.nextTerminal(model.nodes.items[prod_id].terminalType.tokenTypeIdx);
            }
            return;
        },
        .NonTerminal => {
            if (model.nodes.items[prod_id].idx == 0) {
                model.nodes.items[prod_id].idx = counters.nextNonTerminal(model.nodes.items[prod_id].name);
            }
            return;
        },
        .Option => {
            if (model.nodes.items[prod_id].idx == 0) {
                counters.option_idx += 1;
                model.nodes.items[prod_id].idx = counters.option_idx;
            }
        },
        .Alternation => {
            if (model.nodes.items[prod_id].idx == 0) {
                counters.or_idx += 1;
                model.nodes.items[prod_id].idx = counters.or_idx;
            }
        },
        .Repetition => {
            if (model.nodes.items[prod_id].idx == 0) {
                counters.many_idx += 1;
                model.nodes.items[prod_id].idx = counters.many_idx;
            }
        },
        .RepetitionMandatory => {
            if (model.nodes.items[prod_id].idx == 0) {
                counters.at_least_one_idx += 1;
                model.nodes.items[prod_id].idx = counters.at_least_one_idx;
            }
        },
        .RepetitionWithSeparator => {
            if (model.nodes.items[prod_id].idx == 0) {
                counters.many_sep_idx += 1;
                model.nodes.items[prod_id].idx = counters.many_sep_idx;
            }
        },
        .RepetitionMandatoryWithSeparator => {
            if (model.nodes.items[prod_id].idx == 0) {
                counters.at_least_one_sep_idx += 1;
                model.nodes.items[prod_id].idx = counters.at_least_one_sep_idx;
            }
        },
        .Rule => {},
        .Alternative => {},
    }

    const child_count = model.nodes.items[prod_id].definition.items.len;
    let i: usize = 0;
    while (i < child_count) : (i += 1) {
        const cid = model.nodes.items[prod_id].definition.items[i];
        assignIndicesInNode(model, cid, counters);
    }
}

// ============================================================================
// Occurrence Key Computation (mirrors `parse/grammar/keys.ts`)
// ============================================================================

/// Bit-shift constants matching Chevrotain's fast numeric occurrence keys.
pub const BITS_FOR_METHOD_TYPE: u5 = 4;
pub const BITS_FOR_OCCURRENCE_IDX: u5 = 8;

pub const METHOD_TYPE_TERMINAL: u32 = 1;
pub const METHOD_TYPE_NON_TERMINAL: u32 = 2;
pub const METHOD_TYPE_OPTION: u32 = 3;
pub const METHOD_TYPE_ALTERNATION: u32 = 4;
pub const METHOD_TYPE_REPETITION: u32 = 5;
pub const METHOD_TYPE_REPETITION_MANDATORY: u32 = 6;
pub const METHOD_TYPE_REPETITION_WITH_SEP: u32 = 7;
pub const METHOD_TYPE_REPETITION_MANDATORY_WITH_SEP: u32 = 8;

pub fn getKeyForAutomaticLookahead(
    rule_idx: u32,
    method_type: u32,
    occurrence_idx: usize,
): u64 {
    const r: u64 = @as(u64, rule_idx);
    const m: u64 = @as(u64, method_type);
    const o: u64 = @as(u64, @intCast(occurrence_idx));
    return (r << 16) | (m << 8) | (o & 0xFF);
}

pub fn keyForTerminal(tok_idx: u32, occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_TERMINAL) << 40) | (@as(u64, tok_idx) << 16) | @as(u64, @intCast(occurrence_idx));
}

pub fn keyForNonTerminal(rule_id: usize, occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_NON_TERMINAL) << 40) | (@as(u64, @intCast(rule_id)) << 16) | @as(u64, @intCast(occurrence_idx));
}

pub fn keyForOption(occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_OPTION) << 40) | @as(u64, @intCast(occurrence_idx));
}

pub fn keyForAlternation(occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_ALTERNATION) << 40) | @as(u64, @intCast(occurrence_idx));
}

pub fn keyForRepetition(occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_REPETITION) << 40) | @as(u64, @intCast(occurrence_idx));
}

pub fn keyForRepetitionMandatory(occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_REPETITION_MANDATORY) << 40) | @as(u64, @intCast(occurrence_idx));
}

pub fn keyForRepetitionWithSeparator(occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_REPETITION_WITH_SEP) << 40) | @as(u64, @intCast(occurrence_idx));
}

pub fn keyForRepetitionMandatoryWithSeparator(occurrence_idx: usize): u64 {
    return (@as(u64, METHOD_TYPE_REPETITION_MANDATORY_WITH_SEP) << 40) | @as(u64, @intCast(occurrence_idx));
}

// ============================================================================
// GAST Serialization (`serializeProduction` & `serializeGrammar`)
// ============================================================================

/// Serialized representation of a GAST node (used by `createSyntaxDiagramsCode` and tooling).
pub struct ISerializedGast {
    type_name: string = "",
    name: string = "",
    label: string = "",
    pattern: string = "",
    idx: usize = 0,
    separator_name: string = "",
    separator_label: string = "",
    definition: std.ArrayListUnmanaged(ISerializedGast) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*child of _.definition.items) {
            child.deinit(allocator);
        }
        _.definition.deinit(allocator);
    }
}

/// Serializes a single GAST production tree into `ISerializedGast`.
pub fn serializeProduction(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
): ISerializedGast! {
    if (prod_id >= model.nodes.items.len) {
        return ISerializedGast{ type_name: "Unknown" };
    }
    const prod = model.nodes.items[prod_id];
    let out = ISerializedGast{
        type_name: getProductionTypeName(prod.kind),
        name: prod.name,
        idx: prod.idx,
        definition: .empty,
    };
    errdefer out.deinit(allocator);

    switch (prod.kind) {
        .Terminal => {
            out.name = tokenName(prod.terminalType);
            out.label = tokenLabel(prod.terminalType);
            out.pattern = prod.terminalType.PATTERN.describe();
        },
        .RepetitionWithSeparator => {
            out.separator_name = tokenName(prod.separator);
            out.separator_label = tokenLabel(prod.separator);
        },
        .RepetitionMandatoryWithSeparator => {
            out.separator_name = tokenName(prod.separator);
            out.separator_label = tokenLabel(prod.separator);
        },
        else => {},
    }

    for (child_id of prod.definition.items) {
        const ser_child = try serializeProduction(allocator, model, child_id);
        try out.definition.append(allocator, ser_child);
    }

    return out;
}

/// Serializes all top-level rules in `model` into a list of `ISerializedGast`.
pub fn serializeGrammar(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
): std.ArrayListUnmanaged(ISerializedGast)! {
    let list: std.ArrayListUnmanaged(ISerializedGast) = .empty;
    errdefer {
        for (*item of list.items) item.deinit(allocator);
        list.deinit(allocator);
    }
    for (rid of model.rules.items) {
        const ser = try serializeProduction(allocator, model, rid);
        try list.append(allocator, ser);
    }
    return list;
}

/// Helper to append a JSON-escaped string literal to a byte buffer.
pub fn appendJsonEscaped(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    s: string,
)! {
    try buf.append(allocator, '"');
    for (ch of s) {
        switch (ch) {
            '"' => try buf.appendSlice(allocator, "\\\""),
            '\\' => try buf.appendSlice(allocator, "\\\\"),
            '\n' => try buf.appendSlice(allocator, "\\n"),
            '\r' => try buf.appendSlice(allocator, "\\r"),
            '\t' => try buf.appendSlice(allocator, "\\t"),
            else => {
                if (ch < 0x20) {
                    const esc = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{ch});
                    defer allocator.free(esc);
                    try buf.appendSlice(allocator, esc);
                } else {
                    try buf.append(allocator, ch);
                }
            },
        }
    }
    try buf.append(allocator, '"');
}

fn appendIndent(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    depth: usize,
)! {
    let i: usize = 0;
    while (i < depth) : (i += 1) {
        try buf.appendSlice(allocator, "  ");
    }
}

/// Renders an `ISerializedGast` node into Chevrotain-compatible JSON.
pub fn writeSerializedGastJson(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    node: *const ISerializedGast,
    depth: usize,
)! {
    try buf.appendSlice(allocator, "{\n");
    try appendIndent(allocator, buf, depth + 1);
    try buf.appendSlice(allocator, "\"type\": ");
    try appendJsonEscaped(allocator, buf, node.type_name);

    if (node.name.len > 0) {
        try buf.appendSlice(allocator, ",\n");
        try appendIndent(allocator, buf, depth + 1);
        try buf.appendSlice(allocator, "\"name\": ");
        try appendJsonEscaped(allocator, buf, node.name);
    }
    if (node.label.len > 0) {
        try buf.appendSlice(allocator, ",\n");
        try appendIndent(allocator, buf, depth + 1);
        try buf.appendSlice(allocator, "\"label\": ");
        try appendJsonEscaped(allocator, buf, node.label);
    }
    if (node.pattern.len > 0) {
        try buf.appendSlice(allocator, ",\n");
        try appendIndent(allocator, buf, depth + 1);
        try buf.appendSlice(allocator, "\"pattern\": ");
        try appendJsonEscaped(allocator, buf, node.pattern);
    }
    if (node.idx > 0) {
        try buf.appendSlice(allocator, ",\n");
        try appendIndent(allocator, buf, depth + 1);
        const idx_str = try std.fmt.allocPrint(allocator, "\"idx\": {d}", .{node.idx});
        defer allocator.free(idx_str);
        try buf.appendSlice(allocator, idx_str);
    }
    if (node.separator_name.len > 0) {
        try buf.appendSlice(allocator, ",\n");
        try appendIndent(allocator, buf, depth + 1);
        try buf.appendSlice(allocator, "\"separator\": { \"type\": \"Terminal\", \"name\": ");
        try appendJsonEscaped(allocator, buf, node.separator_name);
        try buf.appendSlice(allocator, ", \"label\": ");
        try appendJsonEscaped(allocator, buf, node.separator_label);
        try buf.appendSlice(allocator, " }");
    }
    if (node.definition.items.len > 0) {
        try buf.appendSlice(allocator, ",\n");
        try appendIndent(allocator, buf, depth + 1);
        try buf.appendSlice(allocator, "\"definition\": [\n");
        let i: usize = 0;
        while (i < node.definition.items.len) : (i += 1) {
            try appendIndent(allocator, buf, depth + 2);
            try writeSerializedGastJson(allocator, buf, &node.definition.items[i], depth + 2);
            if (i + 1 < node.definition.items.len) {
                try buf.appendSlice(allocator, ",\n");
            } else {
                try buf.appendSlice(allocator, "\n");
            }
        }
        try appendIndent(allocator, buf, depth + 1);
        try buf.append(allocator, ']');
    }

    try buf.append(allocator, '\n');
    try appendIndent(allocator, buf, depth);
    try buf.append(allocator, '}');
}

/// Serializes an entire slice of `ISerializedGast` rules into a formatted JSON string.
pub fn serializeGrammarToJson(
    allocator: std.mem.Allocator,
    grammar: []const ISerializedGast,
): string! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    try buf.appendSlice(allocator, "[\n");
    let i: usize = 0;
    while (i < grammar.len) : (i += 1) {
        try appendIndent(allocator, *buf, 1);
        try writeSerializedGastJson(allocator, *buf, &grammar[i], 1);
        if (i + 1 < grammar.len) {
            try buf.appendSlice(allocator, ",\n");
        } else {
            try buf.appendSlice(allocator, "\n");
        }
    }
    try buf.append(allocator, ']');
    return try buf.toOwnedSlice(allocator);
}
