// packages/lalrpop/src/lr1_first_follow.cp
// Ported from lalrpop@0.23.2 `src/lr1/first/mod.rs`, `src/lr1/core/mod.rs`, and `src/lr1/lookahead.rs`
// Complete FIRST/FOLLOW/NULLABLE fixpoint computation, LR(1) items, state transitions,
// ACTION/GOTO tables, and Shift-Reduce / Reduce-Reduce conflict structures.

import { LalrpopError, BitSet } from "./session.cp";
import { NormSymbol, Production, NormGrammar } from "./grammar_ast.cp";

// ============================================================================
// FIRST & FOLLOW Sets (`src/lr1/first/mod.rs`)
// ============================================================================

/// Precomputed FIRST sets and NULLABLE flags for every nonterminal in a `NormGrammar`.
pub struct FirstSets {
    num_terminals: usize;
    num_nonterminals: usize;
    first_nt: []BitSet;
    nullable_nt: []bool;

    pub static fn compute(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!FirstSets {
        let nt_n = grammar.numNonterminals();
        let t_n = grammar.numTerminals();

        let first_nt = unsafe { alloc.alloc(BitSet, nt_n) } catch return LalrpopError.OutOfMemory;
        let nullable_nt = unsafe { alloc.alloc(bool, nt_n) } catch {
            unsafe { alloc.free(first_nt); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < nt_n) {
            first_nt[i] = BitSet.init(alloc, t_n) catch {
                let k: usize = 0;
                while (k < i) {
                    first_nt[k].deinit(alloc);
                    k += 1;
                }
                unsafe { alloc.free(first_nt); }
                unsafe { alloc.free(nullable_nt); }
                return LalrpopError.OutOfMemory;
            };
            nullable_nt[i] = false;
            i += 1;
        }

        // Fixpoint iteration over all productions
        let changed = true;
        while (changed) {
            changed = false;
            let p_idx: usize = 0;
            while (p_idx < grammar.productions.len) {
                let prod = grammar.productions[p_idx];
                let lhs = prod.lhs;
                let all_nullable = true;

                let s_idx: usize = 0;
                while (s_idx < prod.rhs.len) {
                    let sym = prod.rhs[s_idx];
                    if (sym.isTerminal()) {
                        if (first_nt[lhs].insert(sym.id)) changed = true;
                        all_nullable = false;
                        break;
                    } else {
                        if (first_nt[lhs].unionWith(first_nt[sym.id])) changed = true;
                        if (!nullable_nt[sym.id]) {
                            all_nullable = false;
                            break;
                        }
                    }
                    s_idx += 1;
                }

                if (all_nullable && !nullable_nt[lhs]) {
                    nullable_nt[lhs] = true;
                    changed = true;
                }
                p_idx += 1;
            }
        }

        return FirstSets {
            num_terminals: t_n,
            num_nonterminals: nt_n,
            first_nt: first_nt,
            nullable_nt: nullable_nt,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.first_nt.len) {
            _.first_nt[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.first_nt); }
        unsafe { alloc.free(_.nullable_nt); }
    }

    pub fn isNullable(nt: usize): bool {
        if (nt >= _.nullable_nt.len) return false;
        return _.nullable_nt[nt];
    }

    /// Compute FIRST(symbols || trailing_lookahead) into `out_set` (returns true if `symbols` is nullable).
    pub fn firstOfSequence(symbols: []const NormSymbol, trailing: BitSet, out_set: *BitSet): bool {
        let i: usize = 0;
        while (i < symbols.len) {
            let sym = symbols[i];
            if (sym.isTerminal()) {
                let _ins = out_set.insert(sym.id);
                return false;
            } else {
                let _u = out_set.unionWith(_.first_nt[sym.id]);
                if (!_.nullable_nt[sym.id]) {
                    return false;
                }
            }
            i += 1;
        }
        let _u2 = out_set.unionWith(trailing);
        return true;
    }

    /// Compute FIRST(symbols || single_terminal) into `out_set`.
    pub fn firstOfSequenceWithToken(symbols: []const NormSymbol, lookahead_tid: usize, out_set: *BitSet): bool {
        let i: usize = 0;
        while (i < symbols.len) {
            let sym = symbols[i];
            if (sym.isTerminal()) {
                let _ins = out_set.insert(sym.id);
                return false;
            } else {
                let _u = out_set.unionWith(_.first_nt[sym.id]);
                if (!_.nullable_nt[sym.id]) {
                    return false;
                }
            }
            i += 1;
        }
        let _ins2 = out_set.insert(lookahead_tid);
        return true;
    }
}

/// Precomputed FOLLOW sets for every nonterminal in a `NormGrammar`.
pub struct FollowSets {
    follow_nt: []BitSet;

    pub static fn compute(
        alloc: std.mem.Allocator,
        grammar: *const NormGrammar,
        firsts: *const FirstSets,
    ): LalrpopError!FollowSets {
        let nt_n = grammar.numNonterminals();
        let t_n = grammar.numTerminals();
        let follow = unsafe { alloc.alloc(BitSet, nt_n) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < nt_n) {
            follow[i] = BitSet.init(alloc, t_n) catch {
                let k: usize = 0;
                while (k < i) {
                    follow[k].deinit(alloc);
                    k += 1;
                }
                unsafe { alloc.free(follow); }
                return LalrpopError.OutOfMemory;
            };
            i += 1;
        }

        // EOF is in FOLLOW(__Start) and FOLLOW(Start)
        let _a = follow[grammar.augmented_start_nt].insert(grammar.eof_terminal);
        let _b = follow[grammar.public_start_nt].insert(grammar.eof_terminal);

        let changed = true;
        while (changed) {
            changed = false;
            let p_idx: usize = 0;
            while (p_idx < grammar.productions.len) {
                let prod = grammar.productions[p_idx];
                let s_idx: usize = 0;
                while (s_idx < prod.rhs.len) {
                    let sym = prod.rhs[s_idx];
                    if (!sym.isTerminal()) {
                        let target_nt = sym.id;
                        let tail = prod.rhs[s_idx + 1 .. prod.rhs.len];
                        let tail_nullable = true;
                        let k: usize = 0;
                        while (k < tail.len) {
                            let ts = tail[k];
                            if (ts.isTerminal()) {
                                if (follow[target_nt].insert(ts.id)) changed = true;
                                tail_nullable = false;
                                break;
                            } else {
                                if (follow[target_nt].unionWith(firsts.first_nt[ts.id])) changed = true;
                                if (!firsts.nullable_nt[ts.id]) {
                                    tail_nullable = false;
                                    break;
                                }
                            }
                            k += 1;
                        }
                        if (tail_nullable) {
                            if (follow[target_nt].unionWith(follow[prod.lhs])) changed = true;
                        }
                    }
                    s_idx += 1;
                }
                p_idx += 1;
            }
        }
        return FollowSets { follow_nt: follow };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.follow_nt.len) {
            _.follow_nt[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.follow_nt); }
    }
}

// ============================================================================
// LR(0) / LR(1) Items, Actions, Conflicts & State Machine (`src/lr1/core/mod.rs`)
// ============================================================================

/// Compact LR(0) item `(production_id, dot_position)`.
pub struct LR0Item {
    prod: usize;
    dot: usize;

    pub fn eq(other: LR0Item): bool {
        return _.prod == other.prod && _.dot == other.dot;
    }

    pub fn cmp(other: LR0Item): i8 {
        if (_.prod < other.prod) return -1;
        if (_.prod > other.prod) return 1;
        if (_.dot < other.dot) return -1;
        if (_.dot > other.dot) return 1;
        return 0;
    }
}

/// LR(1) item: an LR(0) item paired with a BitSet of lookahead terminal IDs.
pub struct LR1Item {
    prod: usize;
    dot: usize;
    lookahead: BitSet;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.lookahead.deinit(alloc);
    }

    pub fn core(): LR0Item {
        return LR0Item { prod: _.prod, dot: _.dot };
    }

    pub fn canShift(grammar: *const NormGrammar): bool {
        return _.dot < grammar.productions[_.prod].rhs.len;
    }

    pub fn nextSymbol(grammar: *const NormGrammar): NormSymbol? {
        let rhs = grammar.productions[_.prod].rhs;
        if (_.dot >= rhs.len) return null;
        return rhs[_.dot];
    }
}

pub enum ActionKindLR {
    Error,
    Shift,
    Reduce,
    Accept,
}

/// Entry in the LR ACTION table.
pub struct LRAction {
    kind: ActionKindLR;
    /// Target state ID for `Shift`, or production ID for `Reduce`.
    target: usize;

    pub static fn err(): LRAction {
        return LRAction { kind: ActionKindLR.Error, target: 0 };
    }

    pub static fn shift(state: usize): LRAction {
        return LRAction { kind: ActionKindLR.Shift, target: state };
    }

    pub static fn reduce(prod: usize): LRAction {
        return LRAction { kind: ActionKindLR.Reduce, target: prod };
    }

    pub static fn accept(): LRAction {
        return LRAction { kind: ActionKindLR.Accept, target: 0 };
    }

    pub fn isError(): bool {
        switch (_.kind) {
            ActionKindLR.Error => return true,
            else => return false,
        }
    }

    pub fn eq(other: LRAction): bool {
        return @intFromEnum(_.kind) == @intFromEnum(other.kind) && _.target == other.target;
    }
}

pub enum ConflictKind {
    ShiftReduce,
    ReduceReduce,
}

/// Recorded LR(1)/LALR(1) conflict in a specific state on a specific lookahead terminal.
pub struct LRConflict {
    state: usize;
    lookahead: usize;
    kind: ConflictKind;
    /// For ShiftReduce: target state of shift; for ReduceReduce: first production ID.
    action_a: usize;
    /// For ShiftReduce: production ID of reduce; for ReduceReduce: second production ID.
    action_b: usize;
}

/// A single LR(1)/LALR(1) automaton state with its closure items, terminal actions, and nonterminal gotos.
pub struct LRState {
    id: usize;
    items: []LR1Item;
    /// Terminal transitions: `actions[terminal_id]` (length = `grammar.numTerminals()`).
    actions: []LRAction;
    /// Nonterminal GOTO transitions: `gotos[nt_id]` (-1 if none).
    gotos: []i32;

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.items); }
        unsafe { alloc.free(_.actions); }
        unsafe { alloc.free(_.gotos); }
    }
}

/// Complete built LR(1)/LALR(1)/Lane-Table state machine.
pub struct LRStateMachine {
    states: []LRState;
    conflicts: []LRConflict;
    num_terminals: usize;
    num_nonterminals: usize;
    eof_terminal: usize;
    start_production: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.states.len) {
            _.states[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.states); }
        unsafe { alloc.free(_.conflicts); }
    }

    pub fn numStates(): usize {
        return _.states.len;
    }

    pub fn numConflicts(): usize {
        return _.conflicts.len;
    }

    pub fn hasConflicts(): bool {
        return _.conflicts.len > 0;
    }
}
