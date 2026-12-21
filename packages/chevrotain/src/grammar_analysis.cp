// Chevrotain Grammar Analysis: FIRST/FOLLOW sets, RestWalker, path interpreter, and grammar validation checks.
import { strEq } from "cap:ascii";
import {
    TokenType,
    EOF,
    tokenLabel,
    tokenName,
    areTokenTypesIntersecting,
} from "./tokens.cp";
import {
    IN,
    INVALID_PROD_ID,
    ProdKind,
    Production,
    GrammarModel,
    isOptionalProd,
    isSequenceProd,
    isBranchingProd,
    getProductionDslName,
} from "./gast.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// FIRST Set Computation (mirrors `parse/grammar/first.ts`)
// ============================================================================

/// Appends `tok` to `list` if no TokenType with the same `tokenTypeIdx` is present.
pub fn appendUniqueTokenType(
    allocator: std.mem.Allocator,
    list: *std.ArrayListUnmanaged(TokenType),
    tok: TokenType,
)! {
    for (existing of list.items) {
        if (existing.tokenTypeIdx == tok.tokenTypeIdx) return;
    }
    try list.append(allocator, tok);
}

/// Computes whether a production can match the empty token sequence (epsilon).
pub fn canMatchEmpty(model: *const GrammarModel, prod_id: usize, depth: usize): bool {
    if (depth > 32 || prod_id >= model.nodes.items.len) return false;
    const prod = model.nodes.items[prod_id];
    switch (prod.kind) {
        .Terminal => return false,
        .NonTerminal => {
            if (prod.referencedRuleId == INVALID_PROD_ID) return false;
            return canMatchEmpty(model, prod.referencedRuleId, depth + 1);
        },
        .Option => return true,
        .Repetition => return true,
        .RepetitionWithSeparator => return true,
        .Alternation => {
            for (alt_id of prod.definition.items) {
                if (canMatchEmpty(model, alt_id, depth + 1)) return true;
            }
            return prod.definition.items.len == 0;
        },
        .Rule => {
            for (child_id of prod.definition.items) {
                if (!canMatchEmpty(model, child_id, depth + 1)) return false;
            }
            return true;
        },
        .Alternative => {
            for (child_id of prod.definition.items) {
                if (!canMatchEmpty(model, child_id, depth + 1)) return false;
            }
            return true;
        },
        .RepetitionMandatory => {
            for (child_id of prod.definition.items) {
                if (!canMatchEmpty(model, child_id, depth + 1)) return false;
            }
            return true;
        },
        .RepetitionMandatoryWithSeparator => {
            for (child_id of prod.definition.items) {
                if (!canMatchEmpty(model, child_id, depth + 1)) return false;
            }
            return true;
        },
    }
}

/// Computes the FIRST set (unique TokenTypes) for a single production.
pub fn first(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
): std.ArrayListUnmanaged(TokenType)! {
    let result: std.ArrayListUnmanaged(TokenType) = .empty;
    errdefer result.deinit(allocator);
    let visited: [64]usize = [0; 64];
    try firstInternal(allocator, model, prod_id, *result, *visited, 0);
    return result;
}

fn firstInternal(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    out: *std.ArrayListUnmanaged(TokenType),
    visited: *[64]usize,
    visited_len: usize,
)! {
    if (prod_id >= model.nodes.items.len) return;
    const prod = model.nodes.items[prod_id];

    switch (prod.kind) {
        .Terminal => {
            try appendUniqueTokenType(allocator, out, prod.terminalType);
        },
        .NonTerminal => {
            if (prod.referencedRuleId == INVALID_PROD_ID) return;
            // Cycle guard for left-recursive grammars during validation
            let i: usize = 0;
            while (i < visited_len) : (i += 1) {
                if (visited[i] == prod.referencedRuleId) return;
            }
            let next_len = visited_len;
            if (next_len < 64) {
                visited[next_len] = prod.referencedRuleId;
                next_len += 1;
            }
            try firstInternal(allocator, model, prod.referencedRuleId, out, visited, next_len);
        },
        .Alternation => {
            try firstForBranchingInternal(allocator, model, prod.definition.items, out, visited, visited_len);
        },
        else => {
            try firstForSequenceInternal(allocator, model, prod.definition.items, out, visited, visited_len);
        },
    }
}

/// Computes FIRST set for a sequence of production IDs.
pub fn firstForSequence(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    seq: []const usize,
): std.ArrayListUnmanaged(TokenType)! {
    let result: std.ArrayListUnmanaged(TokenType) = .empty;
    errdefer result.deinit(allocator);
    let visited: [64]usize = [0; 64];
    try firstForSequenceInternal(allocator, model, seq, *result, *visited, 0);
    return result;
}

fn firstForSequenceInternal(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    seq: []const usize,
    out: *std.ArrayListUnmanaged(TokenType),
    visited: *[64]usize,
    visited_len: usize,
)! {
    let i: usize = 0;
    while (i < seq.len) : (i += 1) {
        const sub_id = seq[i];
        try firstInternal(allocator, model, sub_id, out, visited, visited_len);
        if (sub_id >= model.nodes.items.len) break;
        if (!isOptionalProd(model.nodes.items[sub_id]) && !canMatchEmpty(model, sub_id, 0)) {
            break;
        }
    }
}

/// Computes FIRST set for a list of alternative branches.
pub fn firstForBranching(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    branches: []const usize,
): std.ArrayListUnmanaged(TokenType)! {
    let result: std.ArrayListUnmanaged(TokenType) = .empty;
    errdefer result.deinit(allocator);
    let visited: [64]usize = [0; 64];
    try firstForBranchingInternal(allocator, model, branches, *result, *visited, 0);
    return result;
}

fn firstForBranchingInternal(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    branches: []const usize,
    out: *std.ArrayListUnmanaged(TokenType),
    visited: *[64]usize,
    visited_len: usize,
)! {
    for (alt_id of branches) {
        try firstInternal(allocator, model, alt_id, out, visited, visited_len);
    }
}

/// Computes FIRST set for a single Terminal production.
pub fn firstForTerminal(
    allocator: std.mem.Allocator,
    tok_type: TokenType,
): std.ArrayListUnmanaged(TokenType)! {
    let result: std.ArrayListUnmanaged(TokenType) = .empty;
    try result.append(allocator, tok_type);
    return result;
}

// ============================================================================
// RestDefinition & Follow Set Computation (mirrors `rest.ts` & `follow.ts`)
// ============================================================================

/// Builds the follow prefix for a NonTerminal occurrence inside a parent rule:
/// `<innerRuleName><occurrenceIdx>_~IN~_`
pub fn buildBetweenProdsFollowPrefix(
    allocator: std.mem.Allocator,
    inner_rule_name: string,
    occurrence_in_parent: usize,
): string! {
    return try std.fmt.allocPrint(allocator, "{s}{d}{s}", .{ inner_rule_name, occurrence_in_parent, IN });
}

/// Builds the follow prefix for a Terminal occurrence inside a rule:
/// `<terminalName><idx>_~IN~_`
pub fn buildInProdFollowPrefix(
    allocator: std.mem.Allocator,
    terminal_name: string,
    idx: usize,
): string! {
    return try std.fmt.allocPrint(allocator, "{s}{d}{s}", .{ terminal_name, idx, IN });
}

/// Computes the "next skip production" slice: returns the tail `seq[skip_idx + 1 ..]`
/// matching upstream `RestDefinition.nextSkipProd`.
pub fn nextSkipProd(seq: []const usize, skip_idx: usize): []const usize {
    if (skip_idx + 1 >= seq.len) return [];
    return seq[skip_idx + 1 ..];
}

/// Single entry in the computed FOLLOW map (`follow_key -> TokenType[]`).
pub struct FollowEntry {
    key: string = "",
    tokens: std.ArrayListUnmanaged(TokenType) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        _.tokens.deinit(allocator);
    }
}

/// Container for all computed FOLLOW sets across a grammar.
pub struct FollowMap {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(FollowEntry) = .empty,

    static fn init(allocator: std.mem.Allocator): FollowMap {
        return FollowMap{
            allocator: allocator,
            entries: .empty,
        };
    }

    fn deinit(*_) {
        for (*e of _.entries.items) {
            e.deinit(_.allocator);
        }
        _.entries.deinit(_.allocator);
    }

    fn put(*_, key_owned: string, tokens: []const TokenType)! {
        for (*e of _.entries.items) {
            if (strEq(e.key, key_owned)) {
                unsafe { _.allocator.free(key_owned); }
                for (t of tokens) {
                    try appendUniqueTokenType(_.allocator, *e.tokens, t);
                }
                return;
            }
        }
        let entry = FollowEntry{ key: key_owned, tokens: .empty };
        errdefer entry.deinit(_.allocator);
        for (t of tokens) {
            try appendUniqueTokenType(_.allocator, *entry.tokens, t);
        }
        try _.entries.append(_.allocator, entry);
    }

    fn get(key: string): []const TokenType {
        for (e of _.entries.items) {
            if (strEq(e.key, key)) return e.tokens.items;
        }
        return [];
    }

    /// Collects all unique follow tokens whose key starts with `prefix`.
    fn collectByPrefix(allocator: std.mem.Allocator, prefix: string): std.ArrayListUnmanaged(TokenType)! {
        let out: std.ArrayListUnmanaged(TokenType) = .empty;
        errdefer out.deinit(allocator);
        for (e of _.entries.items) {
            if (e.key.len >= prefix.len && strEq(e.key[0..prefix.len], prefix)) {
                for (t of e.tokens.items) {
                    try appendUniqueTokenType(allocator, *out, t);
                }
            }
        }
        return out;
    }
}

/// Callback type invoked by `RestWalker` on each Terminal or NonTerminal with `(curr_rest, prev_rest)`.
pub type RestWalkHook = fn (
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod: Production,
    curr_rest: []const usize,
    prev_rest: []const usize,
    ctx: *!?,
);

/// Generic RestWalker traversing a GAST production while maintaining `curr_rest` and `prev_rest`
/// suffix slices (mirrors `parse/grammar/rest.ts`).
pub struct RestWalker {
    ctx: *!? = null,
    onTerminal: RestWalkHook? = null,
    onNonTerminal: RestWalkHook? = null,

    fn walk(
        allocator: std.mem.Allocator,
        model: *const GrammarModel,
        prod_id: usize,
        prev_rest: []const usize,
    )! {
        if (prod_id >= model.nodes.items.len) return;
        const prod = model.nodes.items[prod_id];
        const def = prod.definition.items;

        let i: usize = 0;
        while (i < def.len) : (i += 1) {
            const sub_id = def[i];
            if (sub_id >= model.nodes.items.len) continue;
            const sub = model.nodes.items[sub_id];
            const curr_rest = nextSkipProd(def, i);

            switch (sub.kind) {
                .Terminal => {
                    if (cb := _.onTerminal) {
                        cb(allocator, model, sub, curr_rest, prev_rest, _.ctx);
                    }
                },
                .NonTerminal => {
                    if (cb := _.onNonTerminal) {
                        cb(allocator, model, sub, curr_rest, prev_rest, _.ctx);
                    }
                },
                .Option => {
                    let combined = try concatSlices(allocator, curr_rest, prev_rest);
                    defer { unsafe { allocator.free(combined); } }
                    try _.walk(allocator, model, sub_id, combined);
                },
                .Alternation => {
                    let combined = try concatSlices(allocator, curr_rest, prev_rest);
                    defer { unsafe { allocator.free(combined); } }
                    for (alt_id of sub.definition.items) {
                        try _.walk(allocator, model, alt_id, combined);
                    }
                },
                .Alternative => {
                    let combined = try concatSlices(allocator, curr_rest, prev_rest);
                    defer { unsafe { allocator.free(combined); } }
                    try _.walk(allocator, model, sub_id, combined);
                },
                .Repetition => {
                    // Inside MANY, after one iteration we can repeat `sub_id` or continue with curr_rest + prev_rest
                    let combined = try concatWithSelf(allocator, sub_id, curr_rest, prev_rest);
                    defer { unsafe { allocator.free(combined); } }
                    try _.walk(allocator, model, sub_id, combined);
                },
                .RepetitionMandatory => {
                    let combined = try concatWithSelf(allocator, sub_id, curr_rest, prev_rest);
                    defer { unsafe { allocator.free(combined); } }
                    try _.walk(allocator, model, sub_id, combined);
                },
                .RepetitionWithSeparator => {
                    let combined = try concatWithSelf(allocator, sub_id, curr_rest, prev_rest);
                    defer { unsafe { allocator.free(combined); } }
                    try _.walk(allocator, model, sub_id, combined);
                },
                .RepetitionMandatoryWithSeparator => {
                    let combined = try concatWithSelf(allocator, sub_id, curr_rest, prev_rest);
                    defer { unsafe { allocator.free(combined); } }
                    try _.walk(allocator, model, sub_id, combined);
                },
                .Rule => {
                    try _.walk(allocator, model, sub_id, prev_rest);
                },
            }
        }
    }
}

fn concatSlices(allocator: std.mem.Allocator, a: []const usize, b: []const usize): ([]usize)! {
    let buf = try unsafe { allocator.alloc(usize, a.len + b.len) };
    let idx: usize = 0;
    for (x of a) {
        buf[idx] = x;
        idx += 1;
    }
    for (y of b) {
        buf[idx] = y;
        idx += 1;
    }
    return buf;
}

fn concatWithSelf(
    allocator: std.mem.Allocator,
    self_id: usize,
    a: []const usize,
    b: []const usize,
): ([]usize)! {
    let buf = try unsafe { allocator.alloc(usize, 1 + a.len + b.len) };
    buf[0] = self_id;
    let idx: usize = 1;
    for (x of a) {
        buf[idx] = x;
        idx += 1;
    }
    for (y of b) {
        buf[idx] = y;
        idx += 1;
    }
    return buf;
}

/// Computes FOLLOW sets for all NonTerminal references across all top-level rules
/// (mirrors `computeAllProdsFollows` in `parse/grammar/follow.ts`).
pub fn computeAllProdsFollows(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
): FollowMap! {
    let follows = FollowMap.init(allocator);
    errdefer follows.deinit();

    for (rid of model.rules.items) {
        const top_rule = model.nodes.items[rid];
        try collectRuleFollows(allocator, model, rid, top_rule.name, [], *follows);
    }
    return follows;
}

fn collectRuleFollows(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    top_rule_name: string,
    prev_rest: []const usize,
    follows: *FollowMap,
)! {
    if (prod_id >= model.nodes.items.len) return;
    const prod = model.nodes.items[prod_id];
    const def = prod.definition.items;

    let i: usize = 0;
    while (i < def.len) : (i += 1) {
        const sub_id = def[i];
        if (sub_id >= model.nodes.items.len) continue;
        const sub = model.nodes.items[sub_id];
        const curr_rest = nextSkipProd(def, i);

        switch (sub.kind) {
            .NonTerminal => {
                const prefix = try buildBetweenProdsFollowPrefix(allocator, sub.name, sub.idx);
                defer { unsafe { allocator.free(prefix); } }
                const full_key = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, top_rule_name });
                let full_rest = try concatSlices(allocator, curr_rest, prev_rest);
                defer { unsafe { allocator.free(full_rest); } }
                let first_set = try firstForSequence(allocator, model, full_rest);
                defer first_set.deinit(allocator);
                try follows.put(full_key, first_set.items);
            },
            .Terminal => {},
            .Option => {
                let combined = try concatSlices(allocator, curr_rest, prev_rest);
                defer { unsafe { allocator.free(combined); } }
                try collectRuleFollows(allocator, model, sub_id, top_rule_name, combined, follows);
            },
            .Alternation => {
                let combined = try concatSlices(allocator, curr_rest, prev_rest);
                defer { unsafe { allocator.free(combined); } }
                for (alt_id of sub.definition.items) {
                    try collectRuleFollows(allocator, model, alt_id, top_rule_name, combined, follows);
                }
            },
            .Alternative => {
                let combined = try concatSlices(allocator, curr_rest, prev_rest);
                defer { unsafe { allocator.free(combined); } }
                try collectRuleFollows(allocator, model, sub_id, top_rule_name, combined, follows);
            },
            .Repetition => {
                let combined = try concatWithSelf(allocator, sub_id, curr_rest, prev_rest);
                defer { unsafe { allocator.free(combined); } }
                try collectRuleFollows(allocator, model, sub_id, top_rule_name, combined, follows);
            },
            .RepetitionMandatory => {
                let combined = try concatWithSelf(allocator, sub_id, curr_rest, prev_rest);
                defer { unsafe { allocator.free(combined); } }
                try collectRuleFollows(allocator, model, sub_id, top_rule_name, combined, follows);
            },
            .RepetitionWithSeparator => {
                // Inside MANY_SEP, separator can follow the body
                let combined = try concatSlices(allocator, curr_rest, prev_rest);
                defer { unsafe { allocator.free(combined); } }
                try collectRuleFollows(allocator, model, sub_id, top_rule_name, combined, follows);
            },
            .RepetitionMandatoryWithSeparator => {
                let combined = try concatSlices(allocator, curr_rest, prev_rest);
                defer { unsafe { allocator.free(combined); } }
                try collectRuleFollows(allocator, model, sub_id, top_rule_name, combined, follows);
            },
            .Rule => {
                try collectRuleFollows(allocator, model, sub_id, top_rule_name, prev_rest, follows);
            },
        }
    }
}

/// Builds a map from each top-level rule name to all tokens that can follow it in any caller
/// (mirrors `buildTopProductionToFollows`).
pub fn buildTopProductionToFollows(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    all_follows: *const FollowMap,
): FollowMap! {
    let result = FollowMap.init(allocator);
    errdefer result.deinit();

    for (rid of model.rules.items) {
        const rname = model.nodes.items[rid].name;
        let combined = ManagedVec<TokenType>.init(allocator);

        // Match any entry whose key starts with `<rname><digit>..._~IN~_`
        for (e of all_follows.entries.items) {
            if (e.key.len > rname.len && strEq(e.key[0..rname.len], rname)) {
                const next_c = e.key[rname.len];
                if (next_c >= '0' && next_c <= '9') {
                    for (t of e.tokens.items) {
                        try appendUniqueTokenType(allocator, *combined, t);
                    }
                }
            }
        }
        const key_copy = try unsafe { allocator.dupe(u8, rname) };
        try result.put(key_copy, combined.items);
    }

    return result;
}

// ============================================================================
// Lookahead Path Interpreter (mirrors `parse/grammar/interpreter.ts`)
// ============================================================================

/// A single k-token lookahead sequence (e.g. `[LParen, Identifier, Colon]`).
pub struct TokenPath {
    tokens: std.ArrayListUnmanaged(TokenType) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.tokens.deinit(allocator);
    }

    fn clone(allocator: std.mem.Allocator): TokenPath! {
        let copy = TokenPath{ tokens: .empty };
        for (t of _.tokens.items) {
            try copy.tokens.append(allocator, t);
        }
        return copy;
    }

    fn equals(other: *const TokenPath): bool {
        if (_.tokens.items.len != other.tokens.items.len) return false;
        let i: usize = 0;
        while (i < _.tokens.items.len) : (i += 1) {
            if (_.tokens.items[i].tokenTypeIdx != other.tokens.items[i].tokenTypeIdx) return false;
        }
        return true;
    }

    /// Checks whether two paths overlap (compatible token types at every position up to min length).
    fn intersects(other: *const TokenPath): bool {
        const min_len = if (_.tokens.items.len < other.tokens.items.len)
            _.tokens.items.len
        else
            other.tokens.items.len;
        if (min_len == 0) return _.tokens.items.len == other.tokens.items.len;
        let i: usize = 0;
        while (i < min_len) : (i += 1) {
            if (!areTokenTypesIntersecting(_.tokens.items[i], other.tokens.items[i])) {
                return false;
            }
        }
        return _.tokens.items.len == other.tokens.items.len;
    }
}

/// Collection of `TokenPath` sequences.
pub struct PathCollection {
    allocator: std.mem.Allocator,
    paths: std.ArrayListUnmanaged(TokenPath) = .empty,

    static fn init(allocator: std.mem.Allocator): PathCollection {
        return PathCollection{
            allocator: allocator,
            paths: .empty,
        };
    }

    fn deinit(*_) {
        for (*p of _.paths.items) {
            p.deinit(_.allocator);
        }
        _.paths.deinit(_.allocator);
    }

    fn addUniqueSlice(*_, toks: []const TokenType)! {
        for (existing of _.paths.items) {
            if (existing.tokens.items.len == toks.len) {
                let same = true;
                let i: usize = 0;
                while (i < toks.len) : (i += 1) {
                    if (existing.tokens.items[i].tokenTypeIdx != toks[i].tokenTypeIdx) {
                        same = false;
                        break;
                    }
                }
                if (same) return;
            }
        }
        let copy = TokenPath{ tokens: .empty };
        for (t of toks) {
            try copy.tokens.append(_.allocator, t);
        }
        try _.paths.append(_.allocator, copy);
    }
}

/// Computes all possible token paths of length up to `max_length` starting from a sequence
/// of productions `seq` (mirrors `possiblePathsFrom` in `interpreter.ts`).
pub fn possiblePathsFrom(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    seq: []const usize,
    max_length: usize,
): PathCollection! {
    let result = PathCollection.init(allocator);
    errdefer result.deinit();

    let curr_path = TokenPath{ tokens: .empty };
    defer curr_path.deinit(allocator);

    let rule_stack: [32]usize = [0; 32];
    try collectPathsFromSeq(allocator, model, seq, 0, max_length, *curr_path, *rule_stack, 0, *result);
    return result;
}

fn collectPathsFromSeq(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    seq: []const usize,
    seq_idx: usize,
    max_len: usize,
    curr_path: *TokenPath,
    rule_stack: *[32]usize,
    stack_len: usize,
    out: *PathCollection,
)! {
    // Limit path explosion on pathological grammars
    if (out.paths.items.len >= 512) return;

    if (curr_path.tokens.items.len >= max_len || seq_idx >= seq.len) {
        try out.addUniqueSlice(curr_path.tokens.items);
        return;
    }

    const prod_id = seq[seq_idx];
    if (prod_id >= model.nodes.items.len) {
        try collectPathsFromSeq(allocator, model, seq, seq_idx + 1, max_len, curr_path, rule_stack, stack_len, out);
        return;
    }

    const prod = model.nodes.items[prod_id];
    switch (prod.kind) {
        .Terminal => {
            try curr_path.tokens.append(allocator, prod.terminalType);
            try collectPathsFromSeq(allocator, model, seq, seq_idx + 1, max_len, curr_path, rule_stack, stack_len, out);
            * = curr_path.tokens.pop();
        },
        .NonTerminal => {
            if (prod.referencedRuleId == INVALID_PROD_ID) {
                try collectPathsFromSeq(allocator, model, seq, seq_idx + 1, max_len, curr_path, rule_stack, stack_len, out);
                return;
            }
            // Prevent infinite recursion through cycles
            let occ: usize = 0;
            let k: usize = 0;
            while (k < stack_len) : (k += 1) {
                if (rule_stack[k] == prod.referencedRuleId) occ += 1;
            }
            if (occ >= 2 || stack_len >= 32) {
                try out.addUniqueSlice(curr_path.tokens.items);
                return;
            }
            rule_stack[stack_len] = prod.referencedRuleId;
            const target_def = model.nodes.items[prod.referencedRuleId].definition.items;
            const tail = nextSkipProd(seq, seq_idx);
            let merged = try concatSlices(allocator, target_def, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len + 1, out);
        },
        .Alternation => {
            const tail = nextSkipProd(seq, seq_idx);
            for (alt_id of prod.definition.items) {
                if (alt_id >= model.nodes.items.len) continue;
                const alt_def = model.nodes.items[alt_id].definition.items;
                let merged = try concatSlices(allocator, alt_def, tail);
                defer { unsafe { allocator.free(merged); } }
                try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
            }
        },
        .Alternative => {
            const tail = nextSkipProd(seq, seq_idx);
            let merged = try concatSlices(allocator, prod.definition.items, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
        },
        .Rule => {
            const tail = nextSkipProd(seq, seq_idx);
            let merged = try concatSlices(allocator, prod.definition.items, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
        },
        .Option => {
            const tail = nextSkipProd(seq, seq_idx);
            // Branch 1: take the option
            let merged = try concatSlices(allocator, prod.definition.items, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
            // Branch 2: skip the option
            try collectPathsFromSeq(allocator, model, seq, seq_idx + 1, max_len, curr_path, rule_stack, stack_len, out);
        },
        .Repetition => {
            const tail = nextSkipProd(seq, seq_idx);
            // Branch 1: 1 iteration then tail
            let merged = try concatSlices(allocator, prod.definition.items, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
            // Branch 2: 0 iterations
            try collectPathsFromSeq(allocator, model, seq, seq_idx + 1, max_len, curr_path, rule_stack, stack_len, out);
        },
        .RepetitionMandatory => {
            const tail = nextSkipProd(seq, seq_idx);
            let merged = try concatSlices(allocator, prod.definition.items, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
        },
        .RepetitionWithSeparator => {
            const tail = nextSkipProd(seq, seq_idx);
            // Branch 1: 1 iteration then tail
            let merged = try concatSlices(allocator, prod.definition.items, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
            // Branch 2: 0 iterations
            try collectPathsFromSeq(allocator, model, seq, seq_idx + 1, max_len, curr_path, rule_stack, stack_len, out);
        },
        .RepetitionMandatoryWithSeparator => {
            const tail = nextSkipProd(seq, seq_idx);
            let merged = try concatSlices(allocator, prod.definition.items, tail);
            defer { unsafe { allocator.free(merged); } }
            try collectPathsFromSeq(allocator, model, merged, 0, max_len, curr_path, rule_stack, stack_len, out);
        },
    }
}

/// AbstractNextTerminalAfterProductionWalker equivalent: finds the set of tokens that can
/// immediately follow a given production `target_prod_id` inside `top_rule_id`.
pub fn nextPossibleTokensAfterProduction(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    top_rule_id: usize,
    target_prod_id: usize,
): std.ArrayListUnmanaged(TokenType)! {
    let out: std.ArrayListUnmanaged(TokenType) = .empty;
    errdefer out.deinit(allocator);
    try findNextAfterTarget(allocator, model, top_rule_id, target_prod_id, [], *out);
    return out;
}

fn findNextAfterTarget(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    curr_id: usize,
    target_id: usize,
    prev_rest: []const usize,
    out: *std.ArrayListUnmanaged(TokenType),
)! {
    if (curr_id >= model.nodes.items.len) return;
    const prod = model.nodes.items[curr_id];
    const def = prod.definition.items;

    let i: usize = 0;
    while (i < def.len) : (i += 1) {
        const sub_id = def[i];
        const curr_rest = nextSkipProd(def, i);
        let full_rest = try concatSlices(allocator, curr_rest, prev_rest);
        defer { unsafe { allocator.free(full_rest); } }

        if (sub_id == target_id) {
            let fset = try firstForSequence(allocator, model, full_rest);
            defer fset.deinit(allocator);
            for (t of fset.items) {
                try appendUniqueTokenType(allocator, out, t);
            }
            return;
        }
        try findNextAfterTarget(allocator, model, sub_id, target_id, full_rest, out);
    }
}

// ============================================================================
// Grammar Validation Checks (mirrors `parse/grammar/checks.ts`)
// ============================================================================

/// Error categories matching upstream `ParserDefinitionErrorType`.
pub enum ParserDefinitionErrorType {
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
    CONFLICT_TOKENS_RULES_NAMESPACE,
}

/// Diagnostic error produced by `validateGrammar`.
pub struct IParserDefinitionError {
    message: string = "",
    err_type: ParserDefinitionErrorType = .DUPLICATE_RULE_NAME,
    rule_name: string = "",
    occurrence: usize = 0,
}

/// Validation result owning any allocated error messages.
pub struct GrammarValidationResult {
    allocator: std.mem.Allocator,
    errors: std.ArrayListUnmanaged(IParserDefinitionError) = .empty,
    owned_messages: std.ArrayListUnmanaged(string) = .empty,

    static fn init(allocator: std.mem.Allocator): GrammarValidationResult {
        return GrammarValidationResult{
            allocator: allocator,
            errors: .empty,
            owned_messages: .empty,
        };
    }

    fn deinit(*_) {
        _.errors.deinit(_.allocator);
        for (m of _.owned_messages.items) {
            unsafe { _.allocator.free(m); }
        }
        _.owned_messages.deinit(_.allocator);
    }

    fn addError(
        *_,
        err_type: ParserDefinitionErrorType,
        rule_name: string,
        occurrence: usize,
        msg_owned: string,
    )! {
        try _.owned_messages.append(_.allocator, msg_owned);
        try _.errors.append(_.allocator, IParserDefinitionError{
            message: msg_owned,
            err_type: err_type,
            rule_name: rule_name,
            occurrence: occurrence,
        });
    }

    fn isValid(): bool {
        return _.errors.items.len == 0;
    }
}

/// Checks whether a rule name already exists in `existing_names`.
pub fn validateRuleDoesNotAlreadyExist(
    allocator: std.mem.Allocator,
    rule_name: string,
    existing_names: []const string,
    result: *GrammarValidationResult,
)! {
    for (existing of existing_names) {
        if (strEq(existing, rule_name)) {
            const msg = try std.fmt.allocPrint(
                allocator,
                "Duplicate definition, rule: ->{s}<- is already defined in the grammar",
                .{rule_name},
            );
            try result.addError(.DUPLICATE_RULE_NAME, rule_name, 0, msg);
            return;
        }
    }
}

/// Checks that an overridden rule already exists in the grammar.
pub fn validateRuleIsOverridden(
    allocator: std.mem.Allocator,
    rule_name: string,
    existing_names: []const string,
    result: *GrammarValidationResult,
)! {
    for (existing of existing_names) {
        if (strEq(existing, rule_name)) return;
    }
    const msg = try std.fmt.allocPrint(
        allocator,
        "Invalid rule override, rule: ->{s}<- cannot be overridden in the grammar",
        .{rule_name},
    );
    try result.addError(.INVALID_RULE_OVERRIDE, rule_name, 0, msg);
}

/// Computes a canonical identification string for duplicate-production detection inside a rule.
pub fn identifyProductionForDuplicates(
    allocator: std.mem.Allocator,
    prod: Production,
): string! {
    return switch (prod.kind) {
        .Terminal => try std.fmt.allocPrint(allocator, "CONSUME:{s}:{d}", .{ prod.terminalType.name, prod.idx }),
        .NonTerminal => try std.fmt.allocPrint(allocator, "SUBRULE:{s}:{d}", .{ prod.name, prod.idx }),
        .Option => try std.fmt.allocPrint(allocator, "OPTION:{d}", .{prod.idx}),
        .Alternation => try std.fmt.allocPrint(allocator, "OR:{d}", .{prod.idx}),
        .Repetition => try std.fmt.allocPrint(allocator, "MANY:{d}", .{prod.idx}),
        .RepetitionMandatory => try std.fmt.allocPrint(allocator, "AT_LEAST_ONE:{d}", .{prod.idx}),
        .RepetitionWithSeparator => try std.fmt.allocPrint(allocator, "MANY_SEP:{d}", .{prod.idx}),
        .RepetitionMandatoryWithSeparator => try std.fmt.allocPrint(allocator, "AT_LEAST_ONE_SEP:{d}", .{prod.idx}),
        else => try unsafe { allocator.dupe(u8, "") },
    };
}

/// Checks for duplicate DSL occurrence indices within a single rule (e.g. two `CONSUME(Plus)` without `CONSUME2`).
pub fn validateNoDuplicateProductions(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    rule_id: usize,
    result: *GrammarValidationResult,
)! {
    if (rule_id >= model.nodes.items.len) return;
    const rule_name = model.nodes.items[rule_id].name;

    let seen_keys = ManagedVec<string>.init(allocator);
    defer {
        for (k of seen_keys.items) unsafe { allocator.free(k); }
        seen_keys.deinit();
    }

    try collectDuplicateCheck(allocator, model, rule_id, rule_name, *seen_keys, result);
}

fn collectDuplicateCheck(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    rule_name: string,
    seen_keys: *std.ArrayListUnmanaged(string),
    result: *GrammarValidationResult,
)! {
    if (prod_id >= model.nodes.items.len) return;
    const prod = model.nodes.items[prod_id];

    if (prod.kind != .Rule && prod.kind != .Alternative) {
        const key = try identifyProductionForDuplicates(allocator, prod);
        if (key.len > 0) {
            let duplicate = false;
            for (existing of seen_keys.items) {
                if (strEq(existing, key)) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) {
                unsafe { allocator.free(key); }
                const msg = try std.fmt.allocPrint(
                    allocator,
                    "Duplicate occurrence: ->{s}<- with index {d} in rule ->{s}<-. Use numbered DSL suffixes (e.g. {s}2).",
                    .{ getProductionDslName(prod.kind), prod.idx, rule_name, getProductionDslName(prod.kind) },
                );
                try result.addError(.DUPLICATE_PRODUCTIONS, rule_name, prod.idx, msg);
            } else {
                try seen_keys.append(allocator, key);
            }
        } else {
            unsafe { allocator.free(key); }
        }
    }

    for (child_id of prod.definition.items) {
        try collectDuplicateCheck(allocator, model, child_id, rule_name, seen_keys, result);
    }
}

/// Detects direct and indirect left recursion starting from `rule_id`.
pub fn validateNoLeftRecursion(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    rule_id: usize,
    result: *GrammarValidationResult,
)! {
    if (rule_id >= model.nodes.items.len) return;
    const rule_name = model.nodes.items[rule_id].name;
    let visited: [64]usize = [0; 64];
    const has_left_rec = checkLeftRecursionFrom(model, rule_id, rule_id, *visited, 0, true);
    if (has_left_rec) {
        const msg = try std.fmt.allocPrint(
            allocator,
            "Left Recursion found in grammar starting at rule: ->{s}<-. Chevrotain is an LL(k) parser and cannot parse left-recursive grammars.",
            .{rule_name},
        );
        try result.addError(.LEFT_RECURSION, rule_name, 0, msg);
    }
}

fn checkLeftRecursionFrom(
    model: *const GrammarModel,
    target_rule_id: usize,
    curr_id: usize,
    visited: *[64]usize,
    visited_len: usize,
    is_root: bool,
): bool {
    if (curr_id >= model.nodes.items.len) return false;
    const prod = model.nodes.items[curr_id];

    switch (prod.kind) {
        .Terminal => return false,
        .NonTerminal => {
            if (prod.referencedRuleId == INVALID_PROD_ID) return false;
            if (prod.referencedRuleId == target_rule_id) return true;
            let i: usize = 0;
            while (i < visited_len) : (i += 1) {
                if (visited[i] == prod.referencedRuleId) return false;
            }
            if (visited_len >= 64) return false;
            visited[visited_len] = prod.referencedRuleId;
            return checkLeftRecursionFrom(model, target_rule_id, prod.referencedRuleId, visited, visited_len + 1, false);
        },
        .Alternation => {
            for (alt_id of prod.definition.items) {
                if (checkLeftRecursionFrom(model, target_rule_id, alt_id, visited, visited_len, false)) {
                    return true;
                }
            }
            return false;
        },
        else => {
            // Sequence: walk left-to-right while elements can match empty
            for (child_id of prod.definition.items) {
                if (checkLeftRecursionFrom(model, target_rule_id, child_id, visited, visited_len, false)) {
                    return true;
                }
                if (child_id >= model.nodes.items.len) break;
                if (!isOptionalProd(model.nodes.items[child_id]) && !canMatchEmpty(model, child_id, 0)) {
                    break;
                }
            }
            * = is_root;
            return false;
        },
    }
}

/// Checks that empty alternatives in an `OR` only appear as the last alternative,
/// and validates alternative count & ambiguity.
pub fn validateAlternationsInRule(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    rule_name: string,
    max_lookahead: usize,
    result: *GrammarValidationResult,
)! {
    if (prod_id >= model.nodes.items.len) return;
    const prod = model.nodes.items[prod_id];

    if (prod.kind == .Alternation) {
        const alts = prod.definition.items;
        // Too many alternatives check (Chevrotain limit: 256)
        if (alts.len > 256) {
            const msg = try std.fmt.allocPrint(
                allocator,
                "Too many alternatives ({d}) in OR{d} of rule ->{s}<- (max supported is 256).",
                .{ alts.len, prod.idx, rule_name },
            );
            try result.addError(.TOO_MANY_ALTS, rule_name, prod.idx, msg);
        }

        // Empty non-last alternative check
        let i: usize = 0;
        while (i < alts.len) : (i += 1) {
            const alt_id = alts[i];
            if (alt_id < model.nodes.items.len) {
                const alt = model.nodes.items[alt_id];
                if (alt.definition.items.len == 0 && i + 1 < alts.len) {
                    const msg = try std.fmt.allocPrint(
                        allocator,
                        "Ambiguous empty alternative: <{d}> in <OR{d}> inside <{s}> Rule. Only the last alternative may be an empty alternative.",
                        .{ i + 1, prod.idx, rule_name },
                    );
                    try result.addError(.NONE_LAST_EMPTY_ALT, rule_name, prod.idx, msg);
                }
            }
        }

        // Ambiguous alternatives check (unless IGNORE_AMBIGUITIES or gated predicates)
        if (!prod.ignoreAmbiguities && !prod.hasPredicates && alts.len >= 2) {
            const k = if (prod.maxLookahead > 0) prod.maxLookahead else max_lookahead;
            let alt_paths = try unsafe { allocator.alloc(PathCollection, alts.len) };
            let built: usize = 0;
            errdefer {
                let c: usize = 0;
                while (c < built) : (c += 1) alt_paths[c].deinit();
                unsafe { allocator.free(alt_paths); }
            }

            let a: usize = 0;
            while (a < alts.len) : (a += 1) {
                const alt_def = if (alts[a] < model.nodes.items.len)
                    model.nodes.items[alts[a]].definition.items
                else
                    [];
                alt_paths[a] = try possiblePathsFrom(allocator, model, alt_def, k);
                built += 1;
            }
            defer {
                let c: usize = 0;
                while (c < built) : (c += 1) alt_paths[c].deinit();
                unsafe { allocator.free(alt_paths); }
            }

            // Pairwise overlap detection
            let left: usize = 0;
            while (left < alts.len) : (left += 1) {
                if (alts[left] < model.nodes.items.len && model.nodes.items[alts[left]].ignoreAmbiguities) {
                    continue;
                }
                let right = left + 1;
                while (right < alts.len) : (right += 1) {
                    if (alts[right] < model.nodes.items.len && model.nodes.items[alts[right]].ignoreAmbiguities) {
                        continue;
                    }
                    let conflict = false;
                    for (lp of alt_paths[left].paths.items) {
                        if (lp.tokens.items.len == 0) continue;
                        for (rp of alt_paths[right].paths.items) {
                            if (rp.tokens.items.len == 0) continue;
                            if (lp.intersects(&rp)) {
                                conflict = true;
                                break;
                            }
                        }
                        if (conflict) break;
                    }
                    if (conflict) {
                        const msg = try std.fmt.allocPrint(
                            allocator,
                            "Ambiguous Alternatives Detected: <{d}, {d}> in <OR{d}> inside <{s}> Rule.",
                            .{ left + 1, right + 1, prod.idx, rule_name },
                        );
                        try result.addError(.AMBIGUOUS_ALTS, rule_name, prod.idx, msg);
                    }
                }
            }
        }
    }

    for (child_id of prod.definition.items) {
        try validateAlternationsInRule(allocator, model, child_id, rule_name, max_lookahead, result);
    }
}

/// Runs the full suite of Chevrotain grammar validations on `model`.
pub fn validateGrammar(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    max_lookahead: usize,
): GrammarValidationResult! {
    let result = GrammarValidationResult.init(allocator);
    errdefer result.deinit();

    // 1. Check duplicate rule names
    let seen_rules = ManagedVec<string>.init(allocator);

    for (rid of model.rules.items) {
        const rname = model.nodes.items[rid].name;
        try validateRuleDoesNotAlreadyExist(allocator, rname, seen_rules.items, *result);
        try seen_rules.push(rname);
    }

    // 2. Per-rule checks: unresolved subrules, duplicate occurrences, left recursion, alternations
    for (rid of model.rules.items) {
        const rname = model.nodes.items[rid].name;
        try validateUnresolvedRefsInNode(allocator, model, rid, rname, *result);
        try validateNoDuplicateProductions(allocator, model, rid, *result);
        try validateNoLeftRecursion(allocator, model, rid, *result);
        try validateAlternationsInRule(allocator, model, rid, rname, max_lookahead, *result);
    }

    return result;
}

fn validateUnresolvedRefsInNode(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    rule_name: string,
    result: *GrammarValidationResult,
)! {
    if (prod_id >= model.nodes.items.len) return;
    const prod = model.nodes.items[prod_id];
    if (prod.kind == .NonTerminal && prod.referencedRuleId == INVALID_PROD_ID) {
        const msg = try std.fmt.allocPrint(
            allocator,
            "Invalid grammar: NonTerminal ->{s}<- in rule ->{s}<- references an undefined rule.",
            .{ prod.name, rule_name },
        );
        try result.addError(.UNRESOLVED_SUBRULE_REF, rule_name, prod.idx, msg);
        return;
    }
    for (child_id of prod.definition.items) {
        try validateUnresolvedRefsInNode(allocator, model, child_id, rule_name, result);
    }
}
