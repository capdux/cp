// packages/lalrpop/src/lr1_slr_lr0.cp
// Canonical LR(0) Automaton Builder, SLR(1) Parser Generator, and Grammar Hierarchy Classifier
// (LR(0) < SLR(1) < LALR(1) < LR(1)) for lalrpop@0.23.2.

import { LalrpopError, BitSet, AlgorithmMode, StringBuf } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import {
    FirstSets,
    FollowSets,
    LR0Item,
    LR1Item,
    ActionKindLR,
    LRAction,
    ConflictKind,
    LRConflict,
    LRState,
    LRStateMachine,
} from "./lr1_first_follow.cp";
import { buildStateMachine } from "./lr1_build.cp";

/// Classification of a context-free grammar in the deterministic bottom-up parsing hierarchy.
pub enum GrammarClass {
    LR0,
    SLR1,
    LALR1,
    CanonicalLR1,
    NonLR1,
}

pub fn grammarClassName(cls: GrammarClass): []const u8 {
    switch (cls) {
        GrammarClass.LR0 => return "LR(0)",
        GrammarClass.SLR1 => return "SLR(1)",
        GrammarClass.LALR1 => return "LALR(1)",
        GrammarClass.CanonicalLR1 => return "LR(1)",
        GrammarClass.NonLR1 => return "Non-LR(1) (Ambiguous or LR(k>1))",
    }
}

/// Complete hierarchy classification report comparing LR(0), SLR(1), LALR(1), and Canonical LR(1).
pub struct GrammarClassReport {
    class: GrammarClass;
    lr0_states: usize;
    lr0_conflicts: usize;
    slr1_conflicts: usize;
    lalr1_states: usize;
    lalr1_conflicts: usize;
    lr1_states: usize;
    lr1_conflicts: usize;

    pub fn formatSummary(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, "Grammar Class: ");
        try sb.pushStr(alloc, grammarClassName(_.class));
        try sb.pushStr(alloc, "\n  LR(0):   states=");
        try sb.pushUsize(alloc, _.lr0_states);
        try sb.pushStr(alloc, ", conflicts=");
        try sb.pushUsize(alloc, _.lr0_conflicts);
        try sb.pushStr(alloc, "\n  SLR(1):  states=");
        try sb.pushUsize(alloc, _.lr0_states);
        try sb.pushStr(alloc, ", conflicts=");
        try sb.pushUsize(alloc, _.slr1_conflicts);
        try sb.pushStr(alloc, "\n  LALR(1): states=");
        try sb.pushUsize(alloc, _.lalr1_states);
        try sb.pushStr(alloc, ", conflicts=");
        try sb.pushUsize(alloc, _.lalr1_conflicts);
        try sb.pushStr(alloc, "\n  LR(1):   states=");
        try sb.pushUsize(alloc, _.lr1_states);
        try sb.pushStr(alloc, ", conflicts=");
        try sb.pushUsize(alloc, _.lr1_conflicts);
        try sb.pushByte(alloc, '\n');
        return try sb.toOwnedSlice(alloc);
    }
}

/// Canonical LR(0) item-set builder.
struct LR0SetBuilder {
    items: []LR0Item;
    len: usize;
    cap: usize;

    static fn init(alloc: std.mem.Allocator): LalrpopError!LR0SetBuilder {
        let cap: usize = 16;
        let items = unsafe { alloc.alloc(LR0Item, cap) } catch return LalrpopError.OutOfMemory;
        return LR0SetBuilder { items: items, len: 0, cap: cap };
    }

    fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.items); }
    }

    fn insert(*_, alloc: std.mem.Allocator, prod: usize, dot: usize): LalrpopError!bool {
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i].prod == prod && _.items[i].dot == dot) return false;
            i += 1;
        }
        if (_.len >= _.cap) {
            let next = unsafe { alloc.alloc(LR0Item, _.cap * 2) } catch return LalrpopError.OutOfMemory;
            i = 0;
            while (i < _.len) {
                next[i] = _.items[i];
                i += 1;
            }
            unsafe { alloc.free(_.items); }
            _.items = next;
            _.cap *= 2;
        }
        _.items[_.len] = LR0Item { prod: prod, dot: dot };
        _.len += 1;
        return true;
    }

    fn sortCanonical(*_) {
        let i: usize = 1;
        while (i < _.len) {
            let key = _.items[i];
            let j = i;
            while (j > 0 && _.items[j - 1].cmp(key) > 0) {
                _.items[j] = _.items[j - 1];
                j -= 1;
            }
            _.items[j] = key;
            i += 1;
        }
    }

    fn close(*_, alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!void {
        let changed = true;
        while (changed) {
            changed = false;
            let i: usize = 0;
            while (i < _.len) {
                let p = grammar.productions[_.items[i].prod];
                let d = _.items[i].dot;
                if (d < p.rhs.len && !p.rhs[d].isTerminal()) {
                    let target_nt = p.rhs[d].id;
                    let pid: usize = 0;
                    while (pid < grammar.productions.len) {
                        if (grammar.productions[pid].lhs == target_nt) {
                            if (try _.insert(alloc, pid, 0)) changed = true;
                        }
                        pid += 1;
                    }
                }
                i += 1;
            }
        }
        _.sortCanonical();
    }

    fn eqSlice(other: []const LR0Item): bool {
        if (_.len != other.len) return false;
        let i: usize = 0;
        while (i < _.len) {
            if (!_.items[i].eq(other[i])) return false;
            i += 1;
        }
        return true;
    }

    fn intoOwned(*_, alloc: std.mem.Allocator): LalrpopError![]LR0Item {
        let out = unsafe { alloc.alloc(LR0Item, _.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < _.len) {
            out[i] = _.items[i];
            i += 1;
        }
        unsafe { alloc.free(_.items); }
        _.len = 0;
        return out;
    }
}

/// Build an SLR(1) (if `use_follow == true`) or pure LR(0) (if `use_follow == false`) state machine.
pub fn buildSlr1OrLr0StateMachine(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    use_follow: bool,
    max_states: usize,
): LalrpopError!LRStateMachine {
    let firsts = try FirstSets.compute(alloc, grammar);
    defer firsts.deinit(alloc);
    let follows = try FollowSets.compute(alloc, grammar, &firsts);
    defer follows.deinit(alloc);

    let num_t = grammar.numTerminals();
    let num_nt = grammar.numNonterminals();

    let cap: usize = 64;
    let cores = unsafe { alloc.alloc([]LR0Item, cap) } catch return LalrpopError.OutOfMemory;
    let states = unsafe { alloc.alloc(LRState, cap) } catch {
        unsafe { alloc.free(cores); }
        return LalrpopError.OutOfMemory;
    };
    let state_len: usize = 0;

    // State 0
    let s0 = try LR0SetBuilder.init(alloc);
    let _i0 = try s0.insert(alloc, grammar.start_production, 0);
    try s0.close(alloc, grammar);
    cores[0] = try s0.intoOwned(alloc);
    states[0] = try makeSlrEmptyState(alloc, 0, cores[0], num_t, num_nt);
    state_len = 1;

    let s_idx: usize = 0;
    while (s_idx < state_len) {
        // Terminal transitions
        let tid: usize = 0;
        while (tid < num_t) {
            if (tid == grammar.eof_terminal) {
                tid += 1;
                continue;
            }
            let sym = NormSymbol.terminal(tid);
            let next = try computeLr0Goto(alloc, grammar, cores[s_idx], sym);
            if (next.len > 0) {
                let __pool = Lr0StateBuf { cores: cores, states: states, len: state_len, cap: cap };
                let target = try findOrAddLr0State(alloc, &__pool, &next, num_t, num_nt, max_states);
                cores = __pool.cores; states = __pool.states; state_len = __pool.len; cap = __pool.cap;
                states[s_idx].actions[tid] = LRAction.shift(target);
            } else {
                next.deinit(alloc);
            }
            tid += 1;
        }
        // Nonterminal transitions
        let nid: usize = 0;
        while (nid < num_nt) {
            let sym = NormSymbol.nonterminal(nid);
            let next = try computeLr0Goto(alloc, grammar, cores[s_idx], sym);
            if (next.len > 0) {
                let __pool = Lr0StateBuf { cores: cores, states: states, len: state_len, cap: cap };
                let target = try findOrAddLr0State(alloc, &__pool, &next, num_t, num_nt, max_states);
                cores = __pool.cores; states = __pool.states; state_len = __pool.len; cap = __pool.cap;
                states[s_idx].gotos[nid] = @intCast(target);
            } else {
                next.deinit(alloc);
            }
            nid += 1;
        }
        s_idx += 1;
    }

    // Populate REDUCE / ACCEPT actions using FOLLOW(lhs) for SLR(1) or all terminals for LR(0)
    let conf_cap: usize = 16;
    let conflicts = unsafe { alloc.alloc(LRConflict, conf_cap) } catch return LalrpopError.OutOfMemory;
    let conf_len: usize = 0;

    s_idx = 0;
    while (s_idx < state_len) {
        let i: usize = 0;
        while (i < cores[s_idx].len) {
            let it = cores[s_idx][i];
            let prod = grammar.productions[it.prod];
            if (it.dot == prod.rhs.len) {
                let tid: usize = 0;
                while (tid < num_t) {
                    let should_reduce = if (use_follow)
                        follows.follow_nt[prod.lhs].contains(tid)
                    else
                        true;
                    if (it.prod == grammar.start_production) {
                        should_reduce = (tid == grammar.eof_terminal);
                    }
                    if (should_reduce) {
                        let new_act = if (it.prod == grammar.start_production && tid == grammar.eof_terminal)
                            LRAction.accept()
                        else
                            LRAction.reduce(it.prod);
                        let existing = states[s_idx].actions[tid];
                        if (existing.isError()) {
                            states[s_idx].actions[tid] = new_act;
                        } else if (!existing.eq(new_act)) {
                            let c_kind = ConflictKind.ReduceReduce;
                            switch (existing.kind) {
                                ActionKindLR.Shift => c_kind = ConflictKind.ShiftReduce,
                                else => c_kind = ConflictKind.ReduceReduce,
                            }
                            if (conf_len >= conf_cap) {
                                let nc = unsafe { alloc.alloc(LRConflict, conf_cap * 2) } catch return LalrpopError.OutOfMemory;
                                let k: usize = 0;
                                while (k < conf_len) {
                                    nc[k] = conflicts[k];
                                    k += 1;
                                }
                                unsafe { alloc.free(conflicts); }
                                conflicts = nc;
                                conf_cap *= 2;
                            }
                            conflicts[conf_len] = LRConflict {
                                state: s_idx,
                                lookahead: tid,
                                kind: c_kind,
                                action_a: existing.target,
                                action_b: new_act.target,
                            };
                            conf_len += 1;
                        }
                    }
                    tid += 1;
                }
            }
            i += 1;
        }
        s_idx += 1;
    }

    // Free temporary core arrays
    let i: usize = 0;
    while (i < state_len) {
        unsafe { alloc.free(cores[i]); }
        i += 1;
    }
    unsafe { alloc.free(cores); }

    let states_out = unsafe { alloc.alloc(LRState, state_len) } catch return LalrpopError.OutOfMemory;
    i = 0;
    while (i < state_len) {
        states_out[i] = states[i];
        i += 1;
    }
    unsafe { alloc.free(states); }

    let conf_out = unsafe { alloc.alloc(LRConflict, conf_len) } catch return LalrpopError.OutOfMemory;
    i = 0;
    while (i < conf_len) {
        conf_out[i] = conflicts[i];
        i += 1;
    }
    unsafe { alloc.free(conflicts); }

    return LRStateMachine {
        states: states_out,
        conflicts: conf_out,
        num_terminals: num_t,
        num_nonterminals: num_nt,
        eof_terminal: grammar.eof_terminal,
        start_production: grammar.start_production,
    };
}

fn computeLr0Goto(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    core: []const LR0Item,
    sym: NormSymbol,
): LalrpopError!LR0SetBuilder {
    let next = try LR0SetBuilder.init(alloc);
    let i: usize = 0;
    while (i < core.len) {
        let p = grammar.productions[core[i].prod];
        if (core[i].dot < p.rhs.len && p.rhs[core[i].dot].eq(sym)) {
            let _ins = try next.insert(alloc, core[i].prod, core[i].dot + 1);
        }
        i += 1;
    }
    if (next.len > 0) {
        try next.close(alloc, grammar);
    }
    return next;
}

fn makeSlrEmptyState(
    alloc: std.mem.Allocator,
    id: usize,
    core: []const LR0Item,
    num_t: usize,
    num_nt: usize,
): LalrpopError!LRState {
    let items = unsafe { alloc.alloc(LR1Item, core.len) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
    while (i < core.len) {
        items[i] = LR1Item {
            prod: core[i].prod,
            dot: core[i].dot,
            lookahead: try BitSet.init(alloc, num_t),
        };
        i += 1;
    }
    let actions = unsafe { alloc.alloc(LRAction, num_t) } catch return LalrpopError.OutOfMemory;
    i = 0;
    while (i < num_t) {
        actions[i] = LRAction.err();
        i += 1;
    }
    let gotos = unsafe { alloc.alloc(i32, num_nt) } catch {
        unsafe { alloc.free(actions); }
        return LalrpopError.OutOfMemory;
    };
    i = 0;
    while (i < num_nt) {
        gotos[i] = -1;
        i += 1;
    }
    return LRState { id: id, items: items, actions: actions, gotos: gotos };
}

struct Lr0StateBuf {
    cores: [][]LR0Item,
    states: []LRState,
    len: usize,
    cap: usize,
}

fn findOrAddLr0State(
    alloc: std.mem.Allocator,
    pool: *Lr0StateBuf,
    cand: *LR0SetBuilder,
    num_t: usize,
    num_nt: usize,
    max_states: usize,
): LalrpopError!usize {
    let i: usize = 0;
    while (i < pool.len) {
        if (cand.eqSlice(pool.cores[i])) {
            cand.deinit(alloc);
            return i;
        }
        i += 1;
    }
    if (pool.len >= max_states) {
        cand.deinit(alloc);
        return LalrpopError.ConflictError;
    }
    if (pool.len >= pool.cap) {
        let new_cap = pool.cap * 2;
        let nc = unsafe { alloc.alloc([]LR0Item, new_cap) } catch return LalrpopError.OutOfMemory;
        let ns = unsafe { alloc.alloc(LRState, new_cap) } catch return LalrpopError.OutOfMemory;
        let k: usize = 0;
        while (k < pool.len) {
            nc[k] = pool.cores[k];
            ns[k] = pool.states[k];
            k += 1;
        }
        unsafe { alloc.free(pool.cores); }
        unsafe { alloc.free(pool.states); }
        pool.cores = nc;
        pool.states = ns;
        pool.cap = new_cap;
    }
    let id = pool.len;
    pool.cores[id] = try cand.intoOwned(alloc);
    pool.states[id] = try makeSlrEmptyState(alloc, id, pool.cores[id], num_t, num_nt);
    pool.len += 1;
    return id;
}

/// Classify a `NormGrammar` across LR(0), SLR(1), LALR(1), and Canonical LR(1).
pub fn classifyGrammar(alloc: std.mem.Allocator, grammar: *const NormGrammar, max_states: usize): LalrpopError!GrammarClassReport {
    let lr0 = try buildSlr1OrLr0StateMachine(alloc, grammar, false, max_states);
    defer lr0.deinit(alloc);
    let slr1 = try buildSlr1OrLr0StateMachine(alloc, grammar, true, max_states);
    defer slr1.deinit(alloc);
    let lalr1 = try buildStateMachine(alloc, grammar, AlgorithmMode.Lalr1, max_states);
    defer lalr1.deinit(alloc);
    let lr1 = try buildStateMachine(alloc, grammar, AlgorithmMode.CanonicalLr1, max_states);
    defer lr1.deinit(alloc);

    let cls = GrammarClass.NonLR1;
    if (lr0.numConflicts() == 0) cls = GrammarClass.LR0;
    else if (slr1.numConflicts() == 0) cls = GrammarClass.SLR1;
    else if (lalr1.numConflicts() == 0) cls = GrammarClass.LALR1;
    else if (lr1.numConflicts() == 0) cls = GrammarClass.CanonicalLR1;

    return GrammarClassReport {
        class: cls,
        lr0_states: lr0.numStates(),
        lr0_conflicts: lr0.numConflicts(),
        slr1_conflicts: slr1.numConflicts(),
        lalr1_states: lalr1.numStates(),
        lalr1_conflicts: lalr1.numConflicts(),
        lr1_states: lr1.numStates(),
        lr1_conflicts: lr1.numConflicts(),
    };
}
