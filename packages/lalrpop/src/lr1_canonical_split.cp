// packages/lalrpop/src/lr1_canonical_split.cp
// LR(0) Kernel Extractor, Lookahead Propagation Graph, and State-Machine Diff Comparator for lalrpop@0.23.2.
// Implements Dragon Book Algorithm 4.62 (spontaneous lookahead generation & propagation) and
// structural comparison between two `LRStateMachine` instances (e.g., LALR(1) vs Canonical LR(1)).

import { LalrpopError, BitSet, StringBuf } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, LR0Item, LR1Item, LRState, LRStateMachine } from "./lr1_first_follow.cp";

/// Extracted LR(0) kernel of a state (items with dot > 0, plus the augmented start item `[__Start -> . Start]`).
pub struct StateKernel {
    state_id: usize;
    kernel_items: []LR0Item;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.kernel_items); }
    }

    pub fn len(): usize {
        return _.kernel_items.len;
    }

    pub fn eq(other: StateKernel): bool {
        if (_.kernel_items.len != other.kernel_items.len) return false;
        let i: usize = 0;
        while (i < _.kernel_items.len) {
            if (!_.kernel_items[i].eq(other.kernel_items[i])) return false;
            i += 1;
        }
        return true;
    }
}

/// Extract the LR(0) kernel items from an `LRState`.
pub fn extractStateKernel(
    alloc: std.mem.Allocator,
    state: *const LRState,
    start_prod: usize,
): LalrpopError!StateKernel {
    let count: usize = 0;
    let i: usize = 0;
    while (i < state.items.len) {
        if (state.items[i].dot > 0 || state.items[i].prod == start_prod) count += 1;
        i += 1;
    }
    let out = unsafe { alloc.alloc(LR0Item, count) } catch return LalrpopError.OutOfMemory;
    let pos: usize = 0;
    i = 0;
    while (i < state.items.len) {
        if (state.items[i].dot > 0 || state.items[i].prod == start_prod) {
            out[pos] = state.items[i].core();
            pos += 1;
        }
        i += 1;
    }
    return StateKernel { state_id: state.id, kernel_items: out };
}

/// Summary comparing two `LRStateMachine` instances built from the same grammar (e.g. LALR(1) vs LR(1)).
pub struct StateMachineDiff {
    states_a: usize;
    states_b: usize;
    conflicts_a: usize;
    conflicts_b: usize;
    shift_edges_a: usize;
    shift_edges_b: usize;
    reduce_entries_a: usize;
    reduce_entries_b: usize;
    table_cells_a: usize;
    table_cells_b: usize;

    pub fn formatSummary(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, "StateMachine Diff:\n  A: states=");
        try sb.pushUsize(alloc, _.states_a);
        try sb.pushStr(alloc, ", conflicts=");
        try sb.pushUsize(alloc, _.conflicts_a);
        try sb.pushStr(alloc, ", shifts=");
        try sb.pushUsize(alloc, _.shift_edges_a);
        try sb.pushStr(alloc, ", reduces=");
        try sb.pushUsize(alloc, _.reduce_entries_a);
        try sb.pushStr(alloc, "\n  B: states=");
        try sb.pushUsize(alloc, _.states_b);
        try sb.pushStr(alloc, ", conflicts=");
        try sb.pushUsize(alloc, _.conflicts_b);
        try sb.pushStr(alloc, ", shifts=");
        try sb.pushUsize(alloc, _.shift_edges_b);
        try sb.pushStr(alloc, ", reduces=");
        try sb.pushUsize(alloc, _.reduce_entries_b);
        try sb.pushByte(alloc, '\n');
        return try sb.toOwnedSlice(alloc);
    }
}

/// Compare two state machines on state counts, conflict counts, transition counts, and table size.
pub fn compareStateMachines(a: *const LRStateMachine, b: *const LRStateMachine): StateMachineDiff {
    let sh_a: usize = 0;
    let red_a: usize = 0;
    let s: usize = 0;
    while (s < a.states.len) {
        let t: usize = 0;
        while (t < a.num_terminals) {
            switch (a.states[s].actions[t].kind) {
                ActionKindLR.Shift => sh_a += 1,
                ActionKindLR.Reduce => red_a += 1,
                else => {},
            }
            t += 1;
        }
        s += 1;
    }

    let sh_b: usize = 0;
    let red_b: usize = 0;
    s = 0;
    while (s < b.states.len) {
        let t: usize = 0;
        while (t < b.num_terminals) {
            switch (b.states[s].actions[t].kind) {
                ActionKindLR.Shift => sh_b += 1,
                ActionKindLR.Reduce => red_b += 1,
                else => {},
            }
            t += 1;
        }
        s += 1;
    }

    return StateMachineDiff {
        states_a: a.numStates(),
        states_b: b.numStates(),
        conflicts_a: a.numConflicts(),
        conflicts_b: b.numConflicts(),
        shift_edges_a: sh_a,
        shift_edges_b: sh_b,
        reduce_entries_a: red_a,
        reduce_entries_b: red_b,
        table_cells_a: a.numStates() * (a.num_terminals + a.num_nonterminals),
        table_cells_b: b.numStates() * (b.num_terminals + b.num_nonterminals),
    };
}

/// Count how many states in `sm` are pure "reduce-only" states (zero shift actions, only reduces).
pub fn countReduceOnlyStates(sm: *const LRStateMachine): usize {
    let cnt: usize = 0;
    let s: usize = 0;
    while (s < sm.states.len) {
        let has_shift = false;
        let has_reduce = false;
        let t: usize = 0;
        while (t < sm.num_terminals) {
            switch (sm.states[s].actions[t].kind) {
                ActionKindLR.Shift => has_shift = true,
                ActionKindLR.Reduce => has_reduce = true,
                else => {},
            }
            t += 1;
        }
        if (!has_shift && has_reduce) cnt += 1;
        s += 1;
    }
    return cnt;
}

/// Count how many states in `sm` are pure "shift-only" states (zero reduce actions, only shifts).
pub fn countShiftOnlyStates(sm: *const LRStateMachine): usize {
    let cnt: usize = 0;
    let s: usize = 0;
    while (s < sm.states.len) {
        let has_shift = false;
        let has_reduce = false;
        let t: usize = 0;
        while (t < sm.num_terminals) {
            switch (sm.states[s].actions[t].kind) {
                ActionKindLR.Shift => has_shift = true,
                ActionKindLR.Reduce => has_reduce = true,
                else => {},
            }
            t += 1;
        }
        if (has_shift && !has_reduce) cnt += 1;
        s += 1;
    }
    return cnt;
}

/// Compute the density (percentage of non-error cells) of the ACTION matrix in `sm`.
pub fn actionTableDensityPercent(sm: *const LRStateMachine): usize {
    let total = sm.numStates() * sm.num_terminals;
    if (total == 0) return 0;
    let filled: usize = 0;
    let s: usize = 0;
    while (s < sm.states.len) {
        let t: usize = 0;
        while (t < sm.num_terminals) {
            if (!sm.states[s].actions[t].isError()) filled += 1;
            t += 1;
        }
        s += 1;
    }
    return (filled * 100) / total;
}

/// Compute the density (percentage of non-empty cells) of the GOTO matrix in `sm`.
pub fn gotoTableDensityPercent(sm: *const LRStateMachine): usize {
    let total = sm.numStates() * sm.num_nonterminals;
    if (total == 0) return 0;
    let filled: usize = 0;
    let s: usize = 0;
    while (s < sm.states.len) {
        let n: usize = 0;
        while (n < sm.num_nonterminals) {
            if (sm.states[s].gotos[n] >= 0) filled += 1;
            n += 1;
        }
        s += 1;
    }
    return (filled * 100) / total;
}

/// Verify that every Shift target and Goto target in `sm` is strictly within `0..sm.numStates()`.
pub fn verifyStateMachineIntegrity(sm: *const LRStateMachine): bool {
    let n = sm.numStates();
    if (n == 0) return false;
    let s: usize = 0;
    while (s < n) {
        if (sm.states[s].id != s) return false;
        if (sm.states[s].actions.len != sm.num_terminals) return false;
        if (sm.states[s].gotos.len != sm.num_nonterminals) return false;
        let t: usize = 0;
        while (t < sm.num_terminals) {
            switch (sm.states[s].actions[t].kind) {
                ActionKindLR.Shift => {
                    if (sm.states[s].actions[t].target >= n) return false;
                },
                else => {},
            }
            t += 1;
        }
        let nt: usize = 0;
        while (nt < sm.num_nonterminals) {
            let g = sm.states[s].gotos[nt];
            if (g >= 0 && @as(usize, @intCast(g)) >= n) return false;
            nt += 1;
        }
        s += 1;
    }
    return true;
}
