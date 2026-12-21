// packages/lalrpop/src/lr1_glr_runtime.cp
// Generalized LR (GLR) Multi-Stack Parser Runtime + Incremental Checkpoint Parser
// Supports ambiguous grammars (splitting stacks on Shift/Reduce & Reduce/Reduce conflicts)
// and resumable streaming token parsing with rollback checkpoints.

import { LalrpopError, Span } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, LRAction, LRStateMachine } from "./lr1_first_follow.cp";
import { LexedToken } from "./lexer_dfa.cp";

// ============================================================================
// Incremental Streaming LR(1) Parser with Checkpoint / Rollback
// ============================================================================

pub struct ParserCheckpoint {
    sp: usize;
    tokens_consumed: usize;
    reductions: usize;
}

/// Resumable, token-by-token LR(1) parser supporting `feedToken`, `finish`, `checkpoint`, and `rollback`.
pub struct IncrementalLrParser {
    grammar: *const NormGrammar;
    sm: *const LRStateMachine;
    state_stack: []usize;
    sp: usize;
    tokens_consumed: usize;
    reductions: usize;
    accepted: bool;
    failed: bool;

    pub static fn init(
        alloc: std.mem.Allocator,
        grammar: *const NormGrammar,
        sm: *const LRStateMachine,
    ): LalrpopError!IncrementalLrParser {
        let stack = unsafe { alloc.alloc(usize, 2048) } catch return LalrpopError.OutOfMemory;
        stack[0] = 0;
        return IncrementalLrParser {
            grammar: grammar,
            sm: sm,
            state_stack: stack,
            sp: 1,
            tokens_consumed: 0,
            reductions: 0,
            accepted: false,
            failed: false,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.state_stack); }
    }

    pub fn reset(*_) {
        _.state_stack[0] = 0;
        _.sp = 1;
        _.tokens_consumed = 0;
        _.reductions = 0;
        _.accepted = false;
        _.failed = false;
    }

    pub fn currentState(): usize {
        if (_.sp == 0) return 0;
        return _.state_stack[_.sp - 1];
    }

    pub fn saveCheckpoint(): ParserCheckpoint {
        return ParserCheckpoint {
            sp: _.sp,
            tokens_consumed: _.tokens_consumed,
            reductions: _.reductions,
        };
    }

    pub fn rollback(*_, cp: ParserCheckpoint) {
        if (cp.sp > 0 && cp.sp <= _.state_stack.len) {
            _.sp = cp.sp;
            _.tokens_consumed = cp.tokens_consumed;
            _.reductions = cp.reductions;
            _.accepted = false;
            _.failed = false;
        }
    }

    /// Feed a single lookahead terminal ID into the incremental parser.
    /// Executes all triggered Reduce actions until the token is Shifted (or Accepted / Error).
    pub fn feedToken(*_, tid: usize): LalrpopError!bool {
        if (_.accepted || _.failed) return _.accepted;
        if (tid >= _.sm.num_terminals) {
            _.failed = true;
            return LalrpopError.RuntimeParseError;
        }
        let guard: usize = 0;
        while (guard < 10000) {
            guard += 1;
            let cur = _.state_stack[_.sp - 1];
            let act = _.sm.states[cur].actions[tid];
            switch (act.kind) {
                ActionKindLR.Shift => {
                    if (_.sp >= _.state_stack.len) {
                        _.failed = true;
                        return LalrpopError.RuntimeParseError;
                    }
                    _.state_stack[_.sp] = act.target;
                    _.sp += 1;
                    _.tokens_consumed += 1;
                    return true;
                },
                ActionKindLR.Reduce => {
                    let prod = _.grammar.productions[act.target];
                    if (prod.rhs.len + 1 > _.sp) {
                        _.failed = true;
                        return LalrpopError.RuntimeParseError;
                    }
                    _.sp -= prod.rhs.len;
                    _.reductions += 1;
                    let top = _.state_stack[_.sp - 1];
                    let g = _.sm.states[top].gotos[prod.lhs];
                    if (g < 0) {
                        _.failed = true;
                        return LalrpopError.RuntimeParseError;
                    }
                    _.state_stack[_.sp] = @intCast(g);
                    _.sp += 1;
                },
                ActionKindLR.Accept => {
                    _.accepted = true;
                    return true;
                },
                ActionKindLR.Error => {
                    _.failed = true;
                    return LalrpopError.RuntimeParseError;
                },
            }
        }
        _.failed = true;
        return LalrpopError.RuntimeParseError;
    }

    /// Feed EOF (`$`) and finalize parsing; returns `true` iff accepted.
    pub fn finish(*_): LalrpopError!bool {
        let _ok = try _.feedToken(_.sm.eof_terminal);
        return _.accepted;
    }
}

// ============================================================================
// Generalized LR (GLR) Multi-Stack Parser for Ambiguous Grammars
// ============================================================================

/// A single active parse stack in the GLR frontier.
struct GlrStack {
    states: [256]usize;
    sp: usize;
    reductions: usize;
    alive: bool;
    accepted: bool;
}

/// Collect all valid LR actions for `(state, lookahead)` from `sm`, including BOTH conflicting actions
/// (Shift + all applicable Reduces from `items`), enabling full non-deterministic GLR branching!
fn collectAllActionsForState(
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    state: usize,
    la_tid: usize,
    out: *[16]LRAction,
): usize {
    let count: usize = 0;
    // 1. Primary shift action if present
    let primary = sm.states[state].actions[la_tid];
    switch (primary.kind) {
        ActionKindLR.Shift => {
            out.*[count] = primary;
            count += 1;
        },
        ActionKindLR.Accept => {
            out.*[count] = primary;
            count += 1;
        },
        else => {},
    }
    // 2. All reduce items whose lookahead contains `la_tid`
    let i: usize = 0;
    while (i < sm.states[state].items.len && count < 16) {
        let it = sm.states[state].items[i];
        if (!it.canShift(grammar) && it.lookahead.contains(la_tid)) {
            let act = if (it.prod == sm.start_production && la_tid == sm.eof_terminal)
                LRAction.accept()
            else
                LRAction.reduce(it.prod);
            // Deduplicate against already collected actions
            let dup = false;
            let k: usize = 0;
            while (k < count) {
                if (out.*[k].eq(act)) {
                    dup = true;
                    break;
                }
                k += 1;
            }
            if (!dup) {
                out.*[count] = act;
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

pub struct GlrParseResult {
    accepted: bool;
    num_parses: usize;
    max_active_stacks: usize;
}

/// Run a bounded Generalized LR (GLR) parser over `tokens` (forking stacks on any Shift/Reduce
/// or Reduce/Reduce conflict), counting all valid ambiguous parse derivations!
pub fn runGlrParser(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    tokens: []const LexedToken,
): LalrpopError!GlrParseResult {
    let max_stacks: usize = 64;
    let frontier = unsafe { alloc.alloc(GlrStack, max_stacks) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(frontier); } }
    let next_frontier = unsafe { alloc.alloc(GlrStack, max_stacks) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(next_frontier); } }

    frontier[0] = GlrStack {
        states: undefined,
        sp: 1,
        reductions: 0,
        alive: true,
        accepted: false,
    };
    frontier[0].states[0] = 0;
    let f_len: usize = 1;
    let max_active: usize = 1;
    let accepted_count: usize = 0;

    let pos: usize = 0;
    while (pos <= tokens.len) {
        let la_tid = if (pos < tokens.len) tokens[pos].token_id else sm.eof_terminal;
        let nf_len: usize = 0;

        // First perform all reductions (spawning forked stacks on reduce conflicts)
        let idx: usize = 0;
        while (idx < f_len) {
            if (!frontier[idx].alive) {
                idx += 1;
                continue;
            }
            let cur_state = frontier[idx].states[frontier[idx].sp - 1];
            let acts: [16]LRAction = undefined;
            let n_acts = collectAllActionsForState(grammar, sm, cur_state, la_tid, &acts);

            let a: usize = 0;
            while (a < n_acts) {
                let act = acts[a];
                switch (act.kind) {
                    ActionKindLR.Reduce => {
                        let prod = grammar.productions[act.target];
                        if (prod.rhs.len + 1 <= frontier[idx].sp && f_len < max_stacks) {
                            let forked = frontier[idx];
                            forked.sp -= prod.rhs.len;
                            forked.reductions += 1;
                            let top = forked.states[forked.sp - 1];
                            let g = sm.states[top].gotos[prod.lhs];
                            if (g >= 0 && forked.sp < 256) {
                                forked.states[forked.sp] = @intCast(g);
                                forked.sp += 1;
                                frontier[f_len] = forked;
                                f_len += 1;
                                if (f_len > max_active) max_active = f_len;
                            }
                        }
                    },
                    ActionKindLR.Shift => {
                        if (pos < tokens.len && nf_len < max_stacks && frontier[idx].sp < 256) {
                            let shifted = frontier[idx];
                            shifted.states[shifted.sp] = act.target;
                            shifted.sp += 1;
                            next_frontier[nf_len] = shifted;
                            nf_len += 1;
                        }
                    },
                    ActionKindLR.Accept => {
                        if (pos == tokens.len) {
                            accepted_count += 1;
                        }
                    },
                    ActionKindLR.Error => {},
                }
                a += 1;
            }
            idx += 1;
        }

        if (pos == tokens.len) break;
        // Advance frontier <- next_frontier
        let k: usize = 0;
        while (k < nf_len) {
            frontier[k] = next_frontier[k];
            k += 1;
        }
        f_len = nf_len;
        if (f_len > max_active) max_active = f_len;
        if (f_len == 0) break;
        pos += 1;
    }

    return GlrParseResult {
        accepted: accepted_count > 0,
        num_parses: accepted_count,
        max_active_stacks: max_active,
    };
}
