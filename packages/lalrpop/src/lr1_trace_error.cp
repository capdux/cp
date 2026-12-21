// packages/lalrpop/src/lr1_trace_error.cp
// Ported from lalrpop@0.23.2 `src/lr1/trace/`, `src/lr1/example/`, `src/lr1/error/`, and `src/lr1/report/`
// Conflict diagnostics, BFS shortest-path state tracing, counterexample derivation strings,
// and human-readable LALRPOP state machine reports.

import { LalrpopError, StringBuf } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, ConflictKind, LRConflict, LRStateMachine } from "./lr1_first_follow.cp";

/// A single step along a shortest path from state 0 to a target conflict state.
pub struct TraceStep {
    from_state: usize;
    symbol: NormSymbol;
    to_state: usize;
}

/// Shortest-path witness from start state 0 to a target state in the LR automaton.
pub struct StateTrace {
    steps: []TraceStep;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.steps); }
    }

    /// Format the symbol sequence leading to the target state (e.g. `Expr "+" Expr`).
    pub fn formatPrefix(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        let i: usize = 0;
        while (i < _.steps.len) {
            if (i > 0) try sb.pushByte(alloc, ' ');
            try sb.pushStr(alloc, grammar.symbolName(_.steps[i].symbol));
            i += 1;
        }
        return try sb.toOwnedSlice(alloc);
    }
}

/// BFS shortest path from state 0 to `target_state` over all Shift and Goto transitions.
pub fn traceShortestPath(
    alloc: std.mem.Allocator,
    sm: *const LRStateMachine,
    target_state: usize,
): LalrpopError!StateTrace {
    let n = sm.numStates();
    if (target_state == 0 || target_state >= n) {
        let empty = unsafe { alloc.alloc(TraceStep, 0) } catch return LalrpopError.OutOfMemory;
        return StateTrace { steps: empty };
    }

    let visited = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(visited); } }
    let parent_state = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(parent_state); } }
    let parent_sym = unsafe { alloc.alloc(NormSymbol, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(parent_sym); } }
    let queue = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(queue); } }

    let i: usize = 0;
    while (i < n) {
        visited[i] = false;
        parent_state[i] = 0;
        parent_sym[i] = NormSymbol.terminal(0);
        i += 1;
    }

    let q_head: usize = 0;
    let q_tail: usize = 0;
    visited[0] = true;
    queue[q_tail] = 0;
    q_tail += 1;

    let found = false;
    while (q_head < q_tail) {
        let cur = queue[q_head];
        q_head += 1;
        if (cur == target_state) {
            found = true;
            break;
        }
        // Explore terminal shift edges
        let tid: usize = 0;
        while (tid < sm.num_terminals) {
            let act = sm.states[cur].actions[tid];
            switch (act.kind) {
                ActionKindLR.Shift => {
                    let nxt = act.target;
                    if (nxt < n && !visited[nxt]) {
                        visited[nxt] = true;
                        parent_state[nxt] = cur;
                        parent_sym[nxt] = NormSymbol.terminal(tid);
                        queue[q_tail] = nxt;
                        q_tail += 1;
                    }
                },
                else => {},
            }
            tid += 1;
        }
        // Explore nonterminal goto edges
        let nt_id: usize = 0;
        while (nt_id < sm.num_nonterminals) {
            let g = sm.states[cur].gotos[nt_id];
            if (g >= 0) {
                let nxt: usize = @intCast(g);
                if (nxt < n && !visited[nxt]) {
                    visited[nxt] = true;
                    parent_state[nxt] = cur;
                    parent_sym[nxt] = NormSymbol.nonterminal(nt_id);
                    queue[q_tail] = nxt;
                    q_tail += 1;
                }
            }
            nt_id += 1;
        }
    }

    if (!found) {
        let empty = unsafe { alloc.alloc(TraceStep, 0) } catch return LalrpopError.OutOfMemory;
        return StateTrace { steps: empty };
    }

    // Reconstruct path backwards
    let count: usize = 0;
    let cur = target_state;
    while (cur != 0) {
        count += 1;
        cur = parent_state[cur];
    }

    let steps = unsafe { alloc.alloc(TraceStep, count) } catch return LalrpopError.OutOfMemory;
    let pos = count;
    cur = target_state;
    while (cur != 0) {
        pos -= 1;
        steps[pos] = TraceStep {
            from_state: parent_state[cur],
            symbol: parent_sym[cur],
            to_state: cur,
        };
        cur = parent_state[cur];
    }
    return StateTrace { steps: steps };
}

/// Format a detailed human-readable conflict report explaining every Shift/Reduce and Reduce/Reduce
/// conflict with its shortest-path prefix example and resolution hint (`src/lr1/error/mod.rs`).
pub fn formatConflictReport(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    if (!sm.hasConflicts()) {
        try sb.pushStr(alloc, "No LR(1) conflicts detected.\n");
        return try sb.toOwnedSlice(alloc);
    }

    let i: usize = 0;
    while (i < sm.conflicts.len) {
        let c = sm.conflicts[i];
        switch (c.kind) {
            ConflictKind.ShiftReduce => {
                try sb.pushStr(alloc, "Shift/Reduce conflict detected in state ");
                try sb.pushUsize(alloc, c.state);
                try sb.pushStr(alloc, " on lookahead '");
                try sb.pushStr(alloc, grammar.terminalName(c.lookahead));
                try sb.pushStr(alloc, "':\n");
                try sb.pushStr(alloc, "  - Shift to state ");
                try sb.pushUsize(alloc, c.action_a);
                try sb.pushStr(alloc, "\n  - Reduce by production ");
                try sb.pushUsize(alloc, c.action_b);
                try sb.pushStr(alloc, " (");
                try formatProductionInto(alloc, &sb, grammar, c.action_b);
                try sb.pushStr(alloc, ")\n");
            },
            ConflictKind.ReduceReduce => {
                try sb.pushStr(alloc, "Reduce/Reduce conflict detected in state ");
                try sb.pushUsize(alloc, c.state);
                try sb.pushStr(alloc, " on lookahead '");
                try sb.pushStr(alloc, grammar.terminalName(c.lookahead));
                try sb.pushStr(alloc, "':\n");
                try sb.pushStr(alloc, "  - Reduce by production ");
                try sb.pushUsize(alloc, c.action_a);
                try sb.pushStr(alloc, " (");
                try formatProductionInto(alloc, &sb, grammar, c.action_a);
                try sb.pushStr(alloc, ")\n  - Reduce by production ");
                try sb.pushUsize(alloc, c.action_b);
                try sb.pushStr(alloc, " (");
                try formatProductionInto(alloc, &sb, grammar, c.action_b);
                try sb.pushStr(alloc, ")\n");
            },
        }
        let trace = try traceShortestPath(alloc, sm, c.state);
        defer trace.deinit(alloc);
        let prefix = try trace.formatPrefix(alloc, grammar);
        defer { unsafe { alloc.free(prefix); } }
        try sb.pushStr(alloc, "  Example prefix: ");
        try sb.pushStr(alloc, prefix);
        try sb.pushStr(alloc, " . ");
        try sb.pushStr(alloc, grammar.terminalName(c.lookahead));
        try sb.pushStr(alloc, "\n");
        i += 1;
    }

    return try sb.toOwnedSlice(alloc);
}

fn formatProductionInto(
    alloc: std.mem.Allocator,
    sb: *StringBuf,
    grammar: *const NormGrammar,
    prod_id: usize,
): LalrpopError!void {
    let p = grammar.productions[prod_id];
    try sb.pushStr(alloc, grammar.nonterminalName(p.lhs));
    try sb.pushStr(alloc, " ->");
    if (p.rhs.len == 0) {
        try sb.pushStr(alloc, " <epsilon>");
        return;
    }
    let i: usize = 0;
    while (i < p.rhs.len) {
        try sb.pushByte(alloc, ' ');
        try sb.pushStr(alloc, grammar.symbolName(p.rhs[i]));
        i += 1;
    }
}

/// Generate a complete LALRPOP `.report` dump of all states, items, shifts, reductions, and gotos (`src/lr1/report/mod.rs`).
pub fn generateStateReport(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    try sb.pushStr(alloc, "=== LALRPOP State Machine Report ===\n");
    try sb.pushStr(alloc, "States: ");
    try sb.pushUsize(alloc, sm.numStates());
    try sb.pushStr(alloc, " | Terminals: ");
    try sb.pushUsize(alloc, sm.num_terminals);
    try sb.pushStr(alloc, " | Nonterminals: ");
    try sb.pushUsize(alloc, sm.num_nonterminals);
    try sb.pushStr(alloc, " | Conflicts: ");
    try sb.pushUsize(alloc, sm.numConflicts());
    try sb.pushStr(alloc, "\n\n");

    let s: usize = 0;
    while (s < sm.states.len) {
        try sb.pushStr(alloc, "State ");
        try sb.pushUsize(alloc, s);
        try sb.pushStr(alloc, ":\n");

        let i: usize = 0;
        while (i < sm.states[s].items.len) {
            let item = sm.states[s].items[i];
            let p = grammar.productions[item.prod];
            try sb.pushStr(alloc, "  ");
            try sb.pushStr(alloc, grammar.nonterminalName(p.lhs));
            try sb.pushStr(alloc, " ->");
            let k: usize = 0;
            while (k <= p.rhs.len) {
                if (k == item.dot) try sb.pushStr(alloc, " (*)");
                if (k < p.rhs.len) {
                    try sb.pushByte(alloc, ' ');
                    try sb.pushStr(alloc, grammar.symbolName(p.rhs[k]));
                }
                k += 1;
            }
            try sb.pushByte(alloc, '\n');
            i += 1;
        }

        // Transitions
        let tid: usize = 0;
        while (tid < sm.num_terminals) {
            let act = sm.states[s].actions[tid];
            switch (act.kind) {
                ActionKindLR.Shift => {
                    try sb.pushStr(alloc, "    on '");
                    try sb.pushStr(alloc, grammar.terminalName(tid));
                    try sb.pushStr(alloc, "' shift -> S");
                    try sb.pushUsize(alloc, act.target);
                    try sb.pushByte(alloc, '\n');
                },
                ActionKindLR.Reduce => {
                    try sb.pushStr(alloc, "    on '");
                    try sb.pushStr(alloc, grammar.terminalName(tid));
                    try sb.pushStr(alloc, "' reduce -> P");
                    try sb.pushUsize(alloc, act.target);
                    try sb.pushByte(alloc, '\n');
                },
                ActionKindLR.Accept => {
                    try sb.pushStr(alloc, "    on '$' ACCEPT\n");
                },
                ActionKindLR.Error => {},
            }
            tid += 1;
        }
        s += 1;
    }

    return try sb.toOwnedSlice(alloc);
}
