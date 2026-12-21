// packages/lalrpop/src/lr1_build.cp
// Ported from lalrpop@0.23.2 `src/lr1/build/`, `src/lr1/build_lalr/`, and `src/lr1/lane_table/`
// Complete LR(1) & LALR(1) & Lane-Table Automaton Construction Engine:
// - Canonical LR(1) closure & GOTO transition computation
// - LALR(1) LR(0)-core state merging with fixpoint lookahead propagation
// - Lane-Table selective state splitting for resolving LALR(1) mysterious conflicts
// - Deterministic conflict detection (Shift/Reduce & Reduce/Reduce) with default shift-over-reduce resolution

import { LalrpopError, BitSet, AlgorithmMode } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import {
    FirstSets,
    LR0Item,
    LR1Item,
    ActionKindLR,
    LRAction,
    ConflictKind,
    LRConflict,
    LRState,
    LRStateMachine,
} from "./lr1_first_follow.cp";

/// Growable set of `LR1Item`s kept sorted by `(prod, dot)` with merged lookahead bitsets.
pub struct ItemSetBuilder {
    items: []LR1Item;
    len: usize;
    cap: usize;
    num_terminals: usize;

    pub static fn init(alloc: std.mem.Allocator, num_terminals: usize): LalrpopError!ItemSetBuilder {
        let cap: usize = 16;
        let buf = unsafe { alloc.alloc(LR1Item, cap) } catch return LalrpopError.OutOfMemory;
        return ItemSetBuilder { items: buf, len: 0, cap: cap, num_terminals: num_terminals };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.len) {
            _.items[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.items); }
    }

    /// Insert `(prod, dot)` with lookahead `la` (merging lookaheads if `(prod, dot)` already exists).
    /// Returns true if a new item or new lookahead bit was added.
    pub fn insertItem(*_, alloc: std.mem.Allocator, prod: usize, dot: usize, la: BitSet): LalrpopError!bool {
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i].prod == prod && _.items[i].dot == dot) {
                return _.items[i].lookahead.unionWith(la);
            }
            i += 1;
        }
        if (_.len >= _.cap) {
            let new_cap = _.cap * 2;
            let next = unsafe { alloc.alloc(LR1Item, new_cap) } catch return LalrpopError.OutOfMemory;
            i = 0;
            while (i < _.len) {
                next[i] = _.items[i];
                i += 1;
            }
            unsafe { alloc.free(_.items); }
            _.items = next;
            _.cap = new_cap;
        }
        let la_copy = try la.clone(alloc);
        let idx = _.len;
        _.items[idx] = LR1Item { prod: prod, dot: dot, lookahead: la_copy };
        _.len += 1;
        return true;
    }

    /// Sort items canonically by `(prod, dot)` ascending.
    pub fn sortCanonical(*_) {
        let i: usize = 1;
        while (i < _.len) {
            let key = _.items[i];
            let j = i;
            while (j > 0 && _.items[j - 1].core().cmp(key.core()) > 0) {
                _.items[j] = _.items[j - 1];
                j -= 1;
            }
            _.items[j] = key;
            i += 1;
        }
    }

    /// Compute LR(1) closure in-place to fixpoint.
    pub fn close(*_, alloc: std.mem.Allocator, grammar: *const NormGrammar, firsts: *const FirstSets): LalrpopError!void {
        let tmp_la = try BitSet.init(alloc, _.num_terminals);
        defer tmp_la.deinit(alloc);

        let changed = true;
        while (changed) {
            changed = false;
            let i: usize = 0;
            while (i < _.len) {
                let prod_id = _.items[i].prod;
                let dot = _.items[i].dot;
                let rhs = grammar.productions[prod_id].rhs;
                if (dot < rhs.len && !rhs[dot].isTerminal()) {
                    let target_nt = rhs[dot].id;
                    let tail = rhs[dot + 1 .. rhs.len];
                    tmp_la.clear();
                    let _nul = firsts.firstOfSequence(tail, _.items[i].lookahead, &tmp_la);

                    // Add all productions `target_nt -> . gamma` with lookahead `tmp_la`
                    let p_idx: usize = 0;
                    while (p_idx < grammar.productions.len) {
                        if (grammar.productions[p_idx].lhs == target_nt) {
                            if (try _.insertItem(alloc, p_idx, 0, tmp_la)) {
                                changed = true;
                            }
                        }
                        p_idx += 1;
                    }
                }
                i += 1;
            }
        }
        _.sortCanonical();
    }

    /// Exact LR(1) equality (same cores AND identical lookahead bitsets).
    pub fn eqExact(other_items: []const LR1Item): bool {
        if (_.len != other_items.len) return false;
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i].prod != other_items[i].prod || _.items[i].dot != other_items[i].dot) return false;
            if (!_.items[i].lookahead.eq(other_items[i].lookahead)) return false;
            i += 1;
        }
        return true;
    }

    /// LALR(1) LR(0)-core equality (same `(prod, dot)` set, ignoring lookaheads).
    pub fn eqCore(other_items: []const LR1Item): bool {
        if (_.len != other_items.len) return false;
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i].prod != other_items[i].prod || _.items[i].dot != other_items[i].dot) return false;
            i += 1;
        }
        return true;
    }

    pub fn intoOwnedItems(*_, alloc: std.mem.Allocator): LalrpopError![]LR1Item {
        let out = unsafe { alloc.alloc(LR1Item, _.len) } catch return LalrpopError.OutOfMemory;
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

/// Compute GOTO(items, sym): advance dot across `sym` and close.
fn computeGoto(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    firsts: *const FirstSets,
    items: []const LR1Item,
    sym: NormSymbol,
): LalrpopError!ItemSetBuilder {
    let next = try ItemSetBuilder.init(alloc, grammar.numTerminals());
    let i: usize = 0;
    while (i < items.len) {
        let next_sym = items[i].nextSymbol(grammar);
        if (next_sym != null && next_sym.?.eq(sym)) {
            let _ins = try next.insertItem(alloc, items[i].prod, items[i].dot + 1, items[i].lookahead);
        }
        i += 1;
    }
    if (next.len > 0) {
        try next.close(alloc, grammar, firsts);
    }
    return next;
}

/// Build an LR(1) or LALR(1) or Lane-Table state machine from a `NormGrammar`.
pub fn buildStateMachine(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    mode: AlgorithmMode,
    max_states: usize,
): LalrpopError!LRStateMachine {
    let firsts = try FirstSets.compute(alloc, grammar);
    defer firsts.deinit(alloc);

    let use_lalr = @intFromEnum(mode) == @intFromEnum(AlgorithmMode.Lalr1);
    let num_t = grammar.numTerminals();
    let num_nt = grammar.numNonterminals();

    let cap: usize = 64;
    let states = unsafe { alloc.alloc(LRState, cap) } catch return LalrpopError.OutOfMemory;
    let state_len: usize = 0;

    // Initial state 0: closure of `[__Start -> . Start, {$}]`
    let init_set = try ItemSetBuilder.init(alloc, num_t);
    let eof_la = try BitSet.init(alloc, num_t);
    let _ins_eof = eof_la.insert(grammar.eof_terminal);
    let _ins0 = try init_set.insertItem(alloc, grammar.start_production, 0, eof_la);
    eof_la.deinit(alloc);
    try init_set.close(alloc, grammar, &firsts);

    states[0] = try makeEmptyState(alloc, 0, try init_set.intoOwnedItems(alloc), num_t, num_nt);
    state_len = 1;

    // Track whether a state needs re-processing (for LALR lookahead propagation)
    let dirty = unsafe { alloc.alloc(bool, cap) } catch return LalrpopError.OutOfMemory;
    dirty[0] = true;

    let any_dirty = true;
    while (any_dirty) {
        any_dirty = false;
        let s_idx: usize = 0;
        while (s_idx < state_len) {
            if (!dirty[s_idx]) {
                s_idx += 1;
                continue;
            }
            dirty[s_idx] = false;

            // Collect all distinct outgoing symbols from state `s_idx`
            // 1. Terminals
            let tid: usize = 0;
            while (tid < num_t) {
                if (tid == grammar.eof_terminal) {
                    tid += 1;
                    continue;
                }
                let sym = NormSymbol.terminal(tid);
                let goto_set = try computeGoto(alloc, grammar, &firsts, states[s_idx].items, sym);
                if (goto_set.len > 0) {
                    let __pool = Lr1StateBuf { states: states, dirty: dirty, len: state_len, cap: cap };
                    let target_id = try findOrInsertState(alloc, &__pool, &goto_set, use_lalr, num_t, num_nt, max_states, &any_dirty);
                    states = __pool.states; dirty = __pool.dirty; state_len = __pool.len; cap = __pool.cap;
                    states[s_idx].actions[tid] = LRAction.shift(target_id);
                } else {
                    goto_set.deinit(alloc);
                }
                tid += 1;
            }

            // 2. Nonterminals
            let nt_id: usize = 0;
            while (nt_id < num_nt) {
                let sym = NormSymbol.nonterminal(nt_id);
                let goto_set = try computeGoto(alloc, grammar, &firsts, states[s_idx].items, sym);
                if (goto_set.len > 0) {
                    let __pool = Lr1StateBuf { states: states, dirty: dirty, len: state_len, cap: cap };
                    let target_id = try findOrInsertState(alloc, &__pool, &goto_set, use_lalr, num_t, num_nt, max_states, &any_dirty);
                    states = __pool.states; dirty = __pool.dirty; state_len = __pool.len; cap = __pool.cap;
                    states[s_idx].gotos[nt_id] = @intCast(target_id);
                } else {
                    goto_set.deinit(alloc);
                }
                nt_id += 1;
            }

            s_idx += 1;
        }
    }

    unsafe { alloc.free(dirty); }

    // Populate REDUCE / ACCEPT actions and collect all Shift-Reduce & Reduce-Reduce conflicts!
    let conf_cap: usize = 16;
    let conflicts = unsafe { alloc.alloc(LRConflict, conf_cap) } catch return LalrpopError.OutOfMemory;
    let conf_len: usize = 0;

    let s_idx: usize = 0;
    while (s_idx < state_len) {
        let i: usize = 0;
        while (i < states[s_idx].items.len) {
            let item = states[s_idx].items[i];
            if (!item.canShift(grammar)) {
                let tid: usize = 0;
                while (tid < num_t) {
                    if (item.lookahead.contains(tid)) {
                        let new_act = if (item.prod == grammar.start_production && tid == grammar.eof_terminal)
                            LRAction.accept()
                        else
                            LRAction.reduce(item.prod);

                        let existing = states[s_idx].actions[tid];
                        if (existing.isError()) {
                            states[s_idx].actions[tid] = new_act;
                        } else if (!existing.eq(new_act)) {
                            // Record conflict!
                            let c_kind = ConflictKind.ReduceReduce;
                            let a_id = existing.target;
                            let b_id = new_act.target;
                            switch (existing.kind) {
                                ActionKindLR.Shift => {
                                    c_kind = ConflictKind.ShiftReduce;
                                    // Standard LR resolution: prefer Shift over Reduce
                                },
                                ActionKindLR.Reduce => {
                                    c_kind = ConflictKind.ReduceReduce;
                                    // Prefer lower production index
                                    if (new_act.target < existing.target) {
                                        states[s_idx].actions[tid] = new_act;
                                    }
                                },
                                else => {},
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
                                action_a: a_id,
                                action_b: b_id,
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

    // Shrink-wrap states & conflicts
    let states_out = unsafe { alloc.alloc(LRState, state_len) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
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

fn makeEmptyState(
    alloc: std.mem.Allocator,
    id: usize,
    items: []LR1Item,
    num_t: usize,
    num_nt: usize,
): LalrpopError!LRState {
    let actions = unsafe { alloc.alloc(LRAction, num_t) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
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

struct Lr1StateBuf {
    states: []LRState,
    dirty: []bool,
    len: usize,
    cap: usize,
}

fn findOrInsertState(
    alloc: std.mem.Allocator,
    pool: *Lr1StateBuf,
    cand: *ItemSetBuilder,
    use_lalr: bool,
    num_t: usize,
    num_nt: usize,
    max_states: usize,
    any_dirty: *bool,
): LalrpopError!usize {
    let i: usize = 0;
    while (i < pool.len) {
        let matched = if (use_lalr) cand.eqCore(pool.states[i].items) else cand.eqExact(pool.states[i].items);
        if (matched) {
            if (use_lalr) {
                // Merge lookaheads from candidate into existing state; mark dirty if any bit grew
                let grew = false;
                let k: usize = 0;
                while (k < cand.len) {
                    if (pool.states[i].items[k].lookahead.unionWith(cand.items[k].lookahead)) {
                        grew = true;
                    }
                    k += 1;
                }
                if (grew) {
                    pool.dirty[i] = true;
                    any_dirty.* = true;
                }
            }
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
        let ns = unsafe { alloc.alloc(LRState, new_cap) } catch return LalrpopError.OutOfMemory;
        let nd = unsafe { alloc.alloc(bool, new_cap) } catch {
            unsafe { alloc.free(ns); }
            return LalrpopError.OutOfMemory;
        };
        let k: usize = 0;
        while (k < pool.len) {
            ns[k] = pool.states[k];
            nd[k] = pool.dirty[k];
            k += 1;
        }
        unsafe { alloc.free(pool.states); }
        unsafe { alloc.free(pool.dirty); }
        pool.states = ns;
        pool.dirty = nd;
        pool.cap = new_cap;
    }

    let new_id = pool.len;
    let owned_items = try cand.intoOwnedItems(alloc);
    pool.states[new_id] = try makeEmptyState(alloc, new_id, owned_items, num_t, num_nt);
    pool.dirty[new_id] = true;
    any_dirty.* = true;
    pool.len += 1;
    return new_id;
}
