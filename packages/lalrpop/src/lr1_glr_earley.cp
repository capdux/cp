// packages/lalrpop/src/lr1_glr_earley.cp
// Extended Earley CFG Recognizer + `lalrpop_util::ParseError` runtime error diagnostics
// for cross-checking LALR(1)/LR(1) parsers on arbitrary (including ambiguous/left-recursive) CFGs.

import { LalrpopError, Span, StringBuf } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import { FirstSets, LRStateMachine } from "./lr1_first_follow.cp";
import { expectedTokensForState } from "./lr1_table_compress.cp";
import { LexedToken } from "./lexer_dfa.cp";

// ============================================================================
// `lalrpop_util::ParseError` Runtime Error Model
// ============================================================================

pub enum ParseErrorKind {
    InvalidToken,
    UnrecognizedEof,
    UnrecognizedToken,
    ExtraToken,
    User,
}

pub struct RuntimeParseError {
    kind: ParseErrorKind;
    location: Span;
    found_token: []const u8;
    expected: [][]const u8;
    user_message: []const u8;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.expected); }
    }

    pub fn formatMessage(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);

        switch (_.kind) {
            ParseErrorKind.InvalidToken => {
                try sb.pushStr(alloc, "Invalid token at byte ");
                try sb.pushUsize(alloc, _.location.start);
            },
            ParseErrorKind.UnrecognizedEof => {
                try sb.pushStr(alloc, "Unrecognized EOF found at byte ");
                try sb.pushUsize(alloc, _.location.start);
                try appendExpected(alloc, &sb, _.expected);
            },
            ParseErrorKind.UnrecognizedToken => {
                try sb.pushStr(alloc, "Unrecognized token '");
                try sb.pushStr(alloc, _.found_token);
                try sb.pushStr(alloc, "' found at ");
                try sb.pushUsize(alloc, _.location.start);
                try sb.pushByte(alloc, ':');
                try sb.pushUsize(alloc, _.location.end);
                try appendExpected(alloc, &sb, _.expected);
            },
            ParseErrorKind.ExtraToken => {
                try sb.pushStr(alloc, "Extra token '");
                try sb.pushStr(alloc, _.found_token);
                try sb.pushStr(alloc, "' found at ");
                try sb.pushUsize(alloc, _.location.start);
            },
            ParseErrorKind.User => {
                try sb.pushStr(alloc, "User error: ");
                try sb.pushStr(alloc, _.user_message);
            },
        }
        return try sb.toOwnedSlice(alloc);
    }
}

fn appendExpected(alloc: std.mem.Allocator, sb: *StringBuf, expected: []const []const u8): LalrpopError!void {
    if (expected.len == 0) return;
    try sb.pushStr(alloc, "\nExpected one of: ");
    let i: usize = 0;
    while (i < expected.len) {
        if (i > 0) try sb.pushStr(alloc, ", ");
        try sb.pushByte(alloc, '"');
        try sb.pushStr(alloc, expected[i]);
        try sb.pushByte(alloc, '"');
        i += 1;
    }
}

/// Construct a rich `RuntimeParseError` for a failing LR state and lookahead token.
pub fn buildSyntaxError(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    state: usize,
    tok_opt: LexedToken?,
): LalrpopError!RuntimeParseError {
    let expected = try expectedTokensForState(alloc, grammar, sm, state);
    if (tok_opt == null) {
        return RuntimeParseError {
            kind: ParseErrorKind.UnrecognizedEof,
            location: Span.empty(),
            found_token: "",
            expected: expected,
            user_message: "",
        };
    }
    let tok = tok_opt.?;
    return RuntimeParseError {
        kind: ParseErrorKind.UnrecognizedToken,
        location: tok.span,
        found_token: tok.text,
        expected: expected,
        user_message: "",
    };
}

// ============================================================================
// Earley Chart Recognizer (Handles ALL CFGs — ambiguous, left-recursive, nullable!)
// ============================================================================

pub struct EarleyItem {
    prod: usize;
    dot: usize;
    origin: usize;

    pub fn eq(other: EarleyItem): bool {
        return _.prod == other.prod && _.dot == other.dot && _.origin == other.origin;
    }
}

struct EarleyChartSet {
    items: []EarleyItem;
    len: usize;
    cap: usize;

    static fn init(alloc: std.mem.Allocator): LalrpopError!EarleyChartSet {
        let cap: usize = 16;
        let items = unsafe { alloc.alloc(EarleyItem, cap) } catch return LalrpopError.OutOfMemory;
        return EarleyChartSet { items: items, len: 0, cap: cap };
    }

    fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.items); }
    }

    fn add(*_, alloc: std.mem.Allocator, item: EarleyItem): LalrpopError!bool {
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i].eq(item)) return false;
            i += 1;
        }
        if (_.len >= _.cap) {
            let next = unsafe { alloc.alloc(EarleyItem, _.cap * 2) } catch return LalrpopError.OutOfMemory;
            i = 0;
            while (i < _.len) {
                next[i] = _.items[i];
                i += 1;
            }
            unsafe { alloc.free(_.items); }
            _.items = next;
            _.cap *= 2;
        }
        _.items[_.len] = item;
        _.len += 1;
        return true;
    }
}

/// Complete Earley recognizer for any `NormGrammar` (supports Aycock-Horspool nullable prediction!).
/// Returns `true` iff `tokens` is in the language `L(grammar)`.
pub fn earleyRecognize(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    tokens: []const LexedToken,
): LalrpopError!bool {
    let firsts = try FirstSets.compute(alloc, grammar);
    defer firsts.deinit(alloc);

    let n = tokens.len;
    let chart = unsafe { alloc.alloc(EarleyChartSet, n + 1) } catch return LalrpopError.OutOfMemory;
    let c_idx: usize = 0;
    while (c_idx <= n) {
        chart[c_idx] = EarleyChartSet.init(alloc) catch {
            let k: usize = 0;
            while (k < c_idx) {
                chart[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(chart); }
            return LalrpopError.OutOfMemory;
        };
        c_idx += 1;
    }

    // Seed chart[0] with `[__Start -> . Start, 0]`
    let _s0 = try chart[0].add(alloc, EarleyItem { prod: grammar.start_production, dot: 0, origin: 0 });

    let pos: usize = 0;
    while (pos <= n) {
        let idx: usize = 0;
        while (idx < chart[pos].len) {
            let item = chart[pos].items[idx];
            let prod = grammar.productions[item.prod];
            if (item.dot < prod.rhs.len) {
                let next_sym = prod.rhs[item.dot];
                if (next_sym.isTerminal()) {
                    // SCAN
                    if (pos < n && tokens[pos].token_id == next_sym.id) {
                        let _a = try chart[pos + 1].add(alloc, EarleyItem {
                            prod: item.prod,
                            dot: item.dot + 1,
                            origin: item.origin,
                        });
                    }
                } else {
                    // PREDICT
                    let target_nt = next_sym.id;
                    let p_idx: usize = 0;
                    while (p_idx < grammar.productions.len) {
                        if (grammar.productions[p_idx].lhs == target_nt) {
                            let _a = try chart[pos].add(alloc, EarleyItem {
                                prod: p_idx,
                                dot: 0,
                                origin: pos,
                            });
                        }
                        p_idx += 1;
                    }
                    // Aycock-Horspool: if target_nt is nullable, immediately advance dot
                    if (firsts.isNullable(target_nt)) {
                        let _a2 = try chart[pos].add(alloc, EarleyItem {
                            prod: item.prod,
                            dot: item.dot + 1,
                            origin: item.origin,
                        });
                    }
                }
            } else {
                // COMPLETE
                let lhs_nt = prod.lhs;
                let orig = item.origin;
                let k: usize = 0;
                while (k < chart[orig].len) {
                    let prev = chart[orig].items[k];
                    let prev_prod = grammar.productions[prev.prod];
                    if (prev.dot < prev_prod.rhs.len) {
                        let sym = prev_prod.rhs[prev.dot];
                        if (!sym.isTerminal() && sym.id == lhs_nt) {
                            let _a = try chart[pos].add(alloc, EarleyItem {
                                prod: prev.prod,
                                dot: prev.dot + 1,
                                origin: prev.origin,
                            });
                        }
                    }
                    k += 1;
                }
            }
            idx += 1;
        }
        pos += 1;
    }

    // Accepted iff `[__Start -> Start ., 0]` is in `chart[n]`
    let start_rhs_len = grammar.productions[grammar.start_production].rhs.len;
    let accepted = false;
    let i: usize = 0;
    while (i < chart[n].len) {
        let it = chart[n].items[i];
        if (it.prod == grammar.start_production && it.dot == start_rhs_len && it.origin == 0) {
            accepted = true;
            break;
        }
        i += 1;
    }

    c_idx = 0;
    while (c_idx <= n) {
        chart[c_idx].deinit(alloc);
        c_idx += 1;
    }
    unsafe { alloc.free(chart); }
    return accepted;
}
