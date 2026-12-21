// packages/lalrpop/src/lr1_error_recovery.cp
// Ported from lalrpop@0.23.2 `src/lr1/example/mod.rs` and `lalrpop-util` ErrorRecovery
// Implements:
// - Minimal terminal string derivation (`MinDerivationTable`) for every nonterminal
// - Concrete counterexample synthesis (`ConflictExample`) illustrating Shift/Reduce & Reduce/Reduce conflicts
// - Panic-mode LR(1) error recovery runtime (`ErrorRecoveryRecord`, `runLrParserWithRecovery`)

import { LalrpopError, Span, StringBuf } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, ConflictKind, LRConflict, LRStateMachine } from "./lr1_first_follow.cp";
import { traceShortestPath } from "./lr1_trace_error.cp";
import { LexedToken } from "./lexer_dfa.cp";

// ============================================================================
// Minimal Terminal Derivation Table (`src/lr1/example/mod.rs`)
// ============================================================================

/// Precomputes the shortest terminal token sequence derivable from every nonterminal.
pub struct MinDerivationTable {
    num_nonterminals: usize;
    /// `derivations[nt]` is the shortest slice of terminal IDs derivable from `nt`.
    derivations: [][]usize;
    has_derivation: []bool;

    pub static fn compute(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!MinDerivationTable {
        let n = grammar.numNonterminals();
        let derivs = unsafe { alloc.alloc([]usize, n) } catch return LalrpopError.OutOfMemory;
        let has = unsafe { alloc.alloc(bool, n) } catch {
            unsafe { alloc.free(derivs); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < n) {
            derivs[i] = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
            has[i] = false;
            i += 1;
        }

        // Bellman-Ford / fixpoint shortest-derivation iteration
        let changed = true;
        let iters: usize = 0;
        while (changed && iters < n + 4) {
            changed = false;
            iters += 1;
            let p_idx: usize = 0;
            while (p_idx < grammar.productions.len) {
                let p = grammar.productions[p_idx];
                let total_len: usize = 0;
                let possible = true;
                let s: usize = 0;
                while (s < p.rhs.len) {
                    let sym = p.rhs[s];
                    if (sym.isTerminal()) {
                        total_len += 1;
                    } else {
                        if (!has[sym.id]) {
                            possible = false;
                            break;
                        }
                        total_len += derivs[sym.id].len;
                    }
                    s += 1;
                }
                if (possible && (!has[p.lhs] || total_len < derivs[p.lhs].len)) {
                    let next = unsafe { alloc.alloc(usize, total_len) } catch return LalrpopError.OutOfMemory;
                    let pos: usize = 0;
                    s = 0;
                    while (s < p.rhs.len) {
                        let sym = p.rhs[s];
                        if (sym.isTerminal()) {
                            next[pos] = sym.id;
                            pos += 1;
                        } else {
                            let sub = derivs[sym.id];
                            let k: usize = 0;
                            while (k < sub.len) {
                                next[pos] = sub[k];
                                pos += 1;
                                k += 1;
                            }
                        }
                        s += 1;
                    }
                    unsafe { alloc.free(derivs[p.lhs]); }
                    derivs[p.lhs] = next;
                    has[p.lhs] = true;
                    changed = true;
                }
                p_idx += 1;
            }
        }

        return MinDerivationTable {
            num_nonterminals: n,
            derivations: derivs,
            has_derivation: has,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.derivations.len) {
            unsafe { alloc.free(_.derivations[i]); }
            i += 1;
        }
        unsafe { alloc.free(_.derivations); }
        unsafe { alloc.free(_.has_derivation); }
    }

    /// Expand a sequence of `NormSymbol`s into a concrete terminal ID sequence.
    pub fn expandSymbols(alloc: std.mem.Allocator, syms: []const NormSymbol): LalrpopError![]usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < syms.len) {
            if (syms[i].isTerminal()) {
                total += 1;
            } else if (syms[i].id < _.num_nonterminals && _.has_derivation[syms[i].id]) {
                total += _.derivations[syms[i].id].len;
            }
            i += 1;
        }
        let out = unsafe { alloc.alloc(usize, total) } catch return LalrpopError.OutOfMemory;
        let pos: usize = 0;
        i = 0;
        while (i < syms.len) {
            if (syms[i].isTerminal()) {
                out[pos] = syms[i].id;
                pos += 1;
            } else if (syms[i].id < _.num_nonterminals && _.has_derivation[syms[i].id]) {
                let sub = _.derivations[syms[i].id];
                let k: usize = 0;
                while (k < sub.len) {
                    out[pos] = sub[k];
                    pos += 1;
                    k += 1;
                }
            }
            i += 1;
        }
        return out;
    }
}

/// Concrete counterexample demonstrating a Shift/Reduce or Reduce/Reduce conflict.
pub struct ConflictExample {
    conflict: LRConflict;
    prefix_tokens: []usize;
    lookahead_token: usize;
    rendered: []u8;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.prefix_tokens); }
        unsafe { alloc.free(_.rendered); }
    }
}

/// Synthesize a minimal concrete terminal counterexample for a given `LRConflict`.
pub fn synthesizeConflictExample(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    conflict: LRConflict,
): LalrpopError!ConflictExample {
    let derivs = try MinDerivationTable.compute(alloc, grammar);
    defer derivs.deinit(alloc);

    let trace = try traceShortestPath(alloc, sm, conflict.state);
    defer trace.deinit(alloc);

    let syms = unsafe { alloc.alloc(NormSymbol, trace.steps.len) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(syms); } }
    let i: usize = 0;
    while (i < trace.steps.len) {
        syms[i] = trace.steps[i].symbol;
        i += 1;
    }

    let prefix_toks = try derivs.expandSymbols(alloc, syms);

    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    try sb.pushStr(alloc, "  ");
    let prefix_chars: usize = 0;
    i = 0;
    while (i < prefix_toks.len) {
        if (i > 0) {
            try sb.pushByte(alloc, ' ');
            prefix_chars += 1;
        }
        let tname = grammar.terminalName(prefix_toks[i]);
        try sb.pushStr(alloc, tname);
        prefix_chars += tname.len;
        i += 1;
    }
    if (prefix_toks.len > 0) {
        try sb.pushByte(alloc, ' ');
        prefix_chars += 1;
    }
    let la_name = grammar.terminalName(conflict.lookahead);
    try sb.pushStr(alloc, la_name);
    try sb.pushByte(alloc, '\n');

    // Draw caret underline directly under the conflicting lookahead token
    try sb.pushStr(alloc, "  ");
    i = 0;
    while (i < prefix_chars) {
        try sb.pushByte(alloc, ' ');
        i += 1;
    }
    i = 0;
    while (i < la_name.len) {
        try sb.pushByte(alloc, '^');
        i += 1;
    }
    try sb.pushStr(alloc, " conflict here\n");

    let rendered = try sb.toOwnedSlice(alloc);
    return ConflictExample {
        conflict: conflict,
        prefix_tokens: prefix_toks,
        lookahead_token: conflict.lookahead,
        rendered: rendered,
    };
}

// ============================================================================
// Panic-Mode LR(1) Error Recovery Runtime (`ErrorRecovery`)
// ============================================================================

pub struct RecoveredSyntaxError {
    position: usize;
    unexpected_token_id: usize;
    state: usize;
    dropped_count: usize;
}

pub struct RecoveryParseResult {
    accepted: bool;
    reductions: usize;
    errors: []RecoveredSyntaxError;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.errors); }
    }

    pub fn numErrors(): usize {
        return _.errors.len;
    }
}

/// Run the LR(1) state machine with panic-mode error recovery:
/// When encountering a syntax error, records the error and skips unexpected tokens until
/// a valid shift/reduce/accept recovery point is found (or an explicit `!` error terminal exists).
pub fn runLrParserWithRecovery(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    tokens: []const LexedToken,
    max_errors: usize,
): LalrpopError!RecoveryParseResult {
    let max_stack: usize = 2048;
    let state_stack = unsafe { alloc.alloc(usize, max_stack) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(state_stack); } }
    state_stack[0] = 0;
    let sp: usize = 1;

    let err_cap: usize = 16;
    let errs = unsafe { alloc.alloc(RecoveredSyntaxError, err_cap) } catch return LalrpopError.OutOfMemory;
    let err_len: usize = 0;

    let tok_pos: usize = 0;
    let reductions: usize = 0;
    let accepted = false;
    let steps: usize = 0;

    while (steps < 100000) {
        steps += 1;
        let cur = state_stack[sp - 1];
        let la_tid = if (tok_pos < tokens.len) tokens[tok_pos].token_id else sm.eof_terminal;
        let act = if (la_tid < sm.num_terminals) sm.states[cur].actions[la_tid] else sm.states[cur].actions[sm.eof_terminal];

        switch (act.kind) {
            ActionKindLR.Shift => {
                if (sp >= max_stack) break;
                state_stack[sp] = act.target;
                sp += 1;
                if (tok_pos < tokens.len) tok_pos += 1;
            },
            ActionKindLR.Reduce => {
                let prod = grammar.productions[act.target];
                if (prod.rhs.len + 1 > sp) break;
                sp -= prod.rhs.len;
                reductions += 1;
                let top = state_stack[sp - 1];
                let g = sm.states[top].gotos[prod.lhs];
                if (g < 0) break;
                state_stack[sp] = @intCast(g);
                sp += 1;
            },
            ActionKindLR.Accept => {
                accepted = true;
                break;
            },
            ActionKindLR.Error => {
                if (err_len >= max_errors) break;
                let dropped: usize = 0;
                let start_pos = tok_pos;
                // Skip tokens until one is accepted by current state (or EOF)
                while (tok_pos < tokens.len) {
                    let cand_tid = tokens[tok_pos].token_id;
                    if (cand_tid < sm.num_terminals && !sm.states[cur].actions[cand_tid].isError()) {
                        break;
                    }
                    tok_pos += 1;
                    dropped += 1;
                }
                if (err_len >= err_cap) {
                    let ne = unsafe { alloc.alloc(RecoveredSyntaxError, err_cap * 2) } catch {
                        unsafe { alloc.free(errs); }
                        return LalrpopError.OutOfMemory;
                    };
                    let i: usize = 0;
                    while (i < err_len) {
                        ne[i] = errs[i];
                        i += 1;
                    }
                    unsafe { alloc.free(errs); }
                    errs = ne;
                    err_cap *= 2;
                }
                errs[err_len] = RecoveredSyntaxError {
                    position: start_pos,
                    unexpected_token_id: la_tid,
                    state: cur,
                    dropped_count: dropped,
                };
                err_len += 1;
                if (dropped == 0) break;
            },
        }
    }

    let errs_out = unsafe { alloc.alloc(RecoveredSyntaxError, err_len) } catch {
        unsafe { alloc.free(errs); }
        return LalrpopError.OutOfMemory;
    };
    let i: usize = 0;
    while (i < err_len) {
        errs_out[i] = errs[i];
        i += 1;
    }
    unsafe { alloc.free(errs); }
    return RecoveryParseResult { accepted: accepted, reductions: reductions, errors: errs_out };
}
