// packages/lalrpop/src/lr1_trace_graph.cp
// Ported from lalrpop@0.23.2 `src/lr1/trace/{mod,shift,reduce,trace_graph}/`
// Implements:
// - `TraceGraph`: full shift-trace & reduce-trace derivation graph for conflict explanation
// - Tarjan Strongly Connected Components (SCC) over LR state machines
// - Automaton structural metrics (`AutomatonStats`), dead-state detection, and Graphviz DOT exporter
// - Dual-derivation conflict visualizer comparing Shift path vs Reduce path side-by-side

import { LalrpopError, StringBuf, BitSet } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, ConflictKind, LRConflict, LRStateMachine } from "./lr1_first_follow.cp";
import { traceShortestPath } from "./lr1_trace_error.cp";

// ============================================================================
// TraceGraph: Shift & Reduce Derivation Backtracer (`src/lr1/trace/trace_graph/`)
// ============================================================================

pub enum TraceNodeKind {
    StateNode,
    ShiftEdge,
    ReduceEdge,
    RootNode,
}

pub struct TraceNode {
    id: usize;
    kind: TraceNodeKind;
    state_id: usize;
    prod_id: usize;
    symbol: NormSymbol;
    parent: usize?;
}

/// Directed trace graph capturing shift and reduce derivation chains leading into a conflict.
pub struct TraceGraph {
    nodes: []TraceNode;
    len: usize;
    cap: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!TraceGraph {
        let cap: usize = 64;
        let nodes = unsafe { alloc.alloc(TraceNode, cap) } catch return LalrpopError.OutOfMemory;
        return TraceGraph { nodes: nodes, len: 0, cap: cap };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.nodes); }
    }

    pub fn addNode(*_, alloc: std.mem.Allocator, kind: TraceNodeKind, state_id: usize, prod_id: usize, sym: NormSymbol, parent: usize?): LalrpopError!usize {
        if (_.len >= _.cap) {
            let next = unsafe { alloc.alloc(TraceNode, _.cap * 2) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.len) {
                next[i] = _.nodes[i];
                i += 1;
            }
            unsafe { alloc.free(_.nodes); }
            _.nodes = next;
            _.cap *= 2;
        }
        let id = _.len;
        _.nodes[id] = TraceNode {
            id: id,
            kind: kind,
            state_id: state_id,
            prod_id: prod_id,
            symbol: sym,
            parent: parent,
        };
        _.len += 1;
        return id;
    }

    /// Build a complete trace graph from state 0 to `conflict.state`, attaching both competing branches.
    pub static fn buildForConflict(
        alloc: std.mem.Allocator,
        grammar: *const NormGrammar,
        sm: *const LRStateMachine,
        conflict: LRConflict,
    ): LalrpopError!TraceGraph {
        let g = try TraceGraph.init(alloc);
        let root_id = try g.addNode(alloc, TraceNodeKind.RootNode, 0, grammar.start_production, NormSymbol.nonterminal(grammar.augmented_start_nt), null);

        let trace = try traceShortestPath(alloc, sm, conflict.state);
        defer trace.deinit(alloc);

        let cur_parent = root_id;
        let i: usize = 0;
        while (i < trace.steps.len) {
            cur_parent = try g.addNode(
                alloc,
                TraceNodeKind.ShiftEdge,
                trace.steps[i].to_state,
                0,
                trace.steps[i].symbol,
                cur_parent,
            );
            i += 1;
        }

        // Branch A & Branch B at the conflict point
        switch (conflict.kind) {
            ConflictKind.ShiftReduce => {
                let _sa = try g.addNode(
                    alloc,
                    TraceNodeKind.ShiftEdge,
                    conflict.action_a,
                    0,
                    NormSymbol.terminal(conflict.lookahead),
                    cur_parent,
                );
                let _rb = try g.addNode(
                    alloc,
                    TraceNodeKind.ReduceEdge,
                    conflict.state,
                    conflict.action_b,
                    NormSymbol.nonterminal(grammar.productions[conflict.action_b].lhs),
                    cur_parent,
                );
            },
            ConflictKind.ReduceReduce => {
                let _ra = try g.addNode(
                    alloc,
                    TraceNodeKind.ReduceEdge,
                    conflict.state,
                    conflict.action_a,
                    NormSymbol.nonterminal(grammar.productions[conflict.action_a].lhs),
                    cur_parent,
                );
                let _rb = try g.addNode(
                    alloc,
                    TraceNodeKind.ReduceEdge,
                    conflict.state,
                    conflict.action_b,
                    NormSymbol.nonterminal(grammar.productions[conflict.action_b].lhs),
                    cur_parent,
                );
            },
        }
        return g;
    }

    /// Render the trace graph as a readable tree showing both competing derivations.
    pub fn formatTree(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);

        let i: usize = 0;
        while (i < _.len) {
            let n = _.nodes[i];
            try sb.pushStr(alloc, "[N");
            try sb.pushUsize(alloc, n.id);
            try sb.pushStr(alloc, "] ");
            switch (n.kind) {
                TraceNodeKind.RootNode => try sb.pushStr(alloc, "ROOT S0"),
                TraceNodeKind.StateNode => {
                    try sb.pushStr(alloc, "STATE S");
                    try sb.pushUsize(alloc, n.state_id);
                },
                TraceNodeKind.ShiftEdge => {
                    try sb.pushStr(alloc, "SHIFT '");
                    try sb.pushStr(alloc, grammar.symbolName(n.symbol));
                    try sb.pushStr(alloc, "' -> S");
                    try sb.pushUsize(alloc, n.state_id);
                },
                TraceNodeKind.ReduceEdge => {
                    try sb.pushStr(alloc, "REDUCE P");
                    try sb.pushUsize(alloc, n.prod_id);
                    try sb.pushStr(alloc, " => ");
                    try sb.pushStr(alloc, grammar.symbolName(n.symbol));
                },
            }
            if (n.parent != null) {
                try sb.pushStr(alloc, " (parent=N");
                try sb.pushUsize(alloc, n.parent.?);
                try sb.pushByte(alloc, ')');
            }
            try sb.pushByte(alloc, '\n');
            i += 1;
        }
        return try sb.toOwnedSlice(alloc);
    }
}

// ============================================================================
// Tarjan SCC & Structural Automaton Analysis
// ============================================================================

pub struct AutomatonStats {
    num_states: usize;
    num_shift_edges: usize;
    num_reduce_entries: usize;
    num_goto_edges: usize;
    num_accept_entries: usize;
    num_conflicts: usize;
    num_sccs: usize;
    max_scc_size: usize;
    num_reachable_states: usize;
    max_items_per_state: usize;
    total_items: usize;
}

/// Compute Tarjan Strongly Connected Components over an LR state machine's Shift+Goto graph.
pub struct SccResult {
    /// Component ID for each state (0..num_components-1).
    comp_id: []usize;
    num_components: usize;
    max_component_size: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.comp_id); }
    }
}

struct TarjanCtx {
    sm: *const LRStateMachine;
    index_counter: usize;
    indices: []i32;
    lowlink: []i32;
    on_stack: []bool;
    stack: []usize;
    sp: usize;
    comp_id: []usize;
    num_comps: usize;
    max_comp_size: usize;

    fn strongConnect(*_, v: usize) {
        _.indices[v] = @intCast(_.index_counter);
        _.lowlink[v] = @intCast(_.index_counter);
        _.index_counter += 1;
        _.stack[_.sp] = v;
        _.sp += 1;
        _.on_stack[v] = true;

        // Outgoing Shift edges
        let tid: usize = 0;
        while (tid < _.sm.num_terminals) {
            let act = _.sm.states[v].actions[tid];
            switch (act.kind) {
                ActionKindLR.Shift => {
                    let w = act.target;
                    if (w < _.sm.states.len) {
                        if (_.indices[w] < 0) {
                            _.strongConnect(w);
                            if (_.lowlink[w] < _.lowlink[v]) _.lowlink[v] = _.lowlink[w];
                        } else if (_.on_stack[w]) {
                            if (_.indices[w] < _.lowlink[v]) _.lowlink[v] = _.indices[w];
                        }
                    }
                },
                else => {},
            }
            tid += 1;
        }

        // Outgoing Goto edges
        let nid: usize = 0;
        while (nid < _.sm.num_nonterminals) {
            let g = _.sm.states[v].gotos[nid];
            if (g >= 0) {
                let w: usize = @intCast(g);
                if (w < _.sm.states.len) {
                    if (_.indices[w] < 0) {
                        _.strongConnect(w);
                        if (_.lowlink[w] < _.lowlink[v]) _.lowlink[v] = _.lowlink[w];
                    } else if (_.on_stack[w]) {
                        if (_.indices[w] < _.lowlink[v]) _.lowlink[v] = _.indices[w];
                    }
                }
            }
            nid += 1;
        }

        // Root of an SCC
        if (_.lowlink[v] == _.indices[v]) {
            let cid = _.num_comps;
            _.num_comps += 1;
            let c_size: usize = 0;
            while (_.sp > 0) {
                _.sp -= 1;
                let w = _.stack[_.sp];
                _.on_stack[w] = false;
                _.comp_id[w] = cid;
                c_size += 1;
                if (w == v) break;
            }
            if (c_size > _.max_comp_size) _.max_comp_size = c_size;
        }
    }
}

pub fn computeAutomatonSccs(alloc: std.mem.Allocator, sm: *const LRStateMachine): LalrpopError!SccResult {
    let n = sm.numStates();
    let indices = unsafe { alloc.alloc(i32, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(indices); } }
    let lowlink = unsafe { alloc.alloc(i32, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(lowlink); } }
    let on_stack = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(on_stack); } }
    let stack = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(stack); } }
    let comp_id = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;

    let i: usize = 0;
    while (i < n) {
        indices[i] = -1;
        lowlink[i] = -1;
        on_stack[i] = false;
        comp_id[i] = 0;
        i += 1;
    }

    let ctx = TarjanCtx {
        sm: sm,
        index_counter: 0,
        indices: indices,
        lowlink: lowlink,
        on_stack: on_stack,
        stack: stack,
        sp: 0,
        comp_id: comp_id,
        num_comps: 0,
        max_comp_size: 0,
    };

    i = 0;
    while (i < n) {
        if (ctx.indices[i] < 0) {
            ctx.strongConnect(i);
        }
        i += 1;
    }

    return SccResult {
        comp_id: comp_id,
        num_components: ctx.num_comps,
        max_component_size: ctx.max_comp_size,
    };
}

/// Compute comprehensive structural statistics over an `LRStateMachine`.
pub fn computeAutomatonStats(alloc: std.mem.Allocator, sm: *const LRStateMachine): LalrpopError!AutomatonStats {
    let scc = try computeAutomatonSccs(alloc, sm);
    defer scc.deinit(alloc);

    let n = sm.numStates();
    let shifts: usize = 0;
    let reduces: usize = 0;
    let gotos: usize = 0;
    let accepts: usize = 0;
    let max_items: usize = 0;
    let total_items: usize = 0;

    let s: usize = 0;
    while (s < n) {
        let ic = sm.states[s].items.len;
        total_items += ic;
        if (ic > max_items) max_items = ic;

        let tid: usize = 0;
        while (tid < sm.num_terminals) {
            switch (sm.states[s].actions[tid].kind) {
                ActionKindLR.Shift => shifts += 1,
                ActionKindLR.Reduce => reduces += 1,
                ActionKindLR.Accept => accepts += 1,
                ActionKindLR.Error => {},
            }
            tid += 1;
        }
        let nid: usize = 0;
        while (nid < sm.num_nonterminals) {
            if (sm.states[s].gotos[nid] >= 0) gotos += 1;
            nid += 1;
        }
        s += 1;
    }

    // BFS from state 0 to count reachable states
    let visited = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(visited); } }
    let q = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(q); } }
    let i: usize = 0;
    while (i < n) {
        visited[i] = false;
        i += 1;
    }
    let reach: usize = 0;
    if (n > 0) {
        visited[0] = true;
        q[0] = 0;
        let qh: usize = 0;
        let qt: usize = 1;
        while (qh < qt) {
            let cur = q[qh];
            qh += 1;
            reach += 1;
            let tid: usize = 0;
            while (tid < sm.num_terminals) {
                switch (sm.states[cur].actions[tid].kind) {
                    ActionKindLR.Shift => {
                        let nxt = sm.states[cur].actions[tid].target;
                        if (nxt < n && !visited[nxt]) {
                            visited[nxt] = true;
                            q[qt] = nxt;
                            qt += 1;
                        }
                    },
                    else => {},
                }
                tid += 1;
            }
            let nid: usize = 0;
            while (nid < sm.num_nonterminals) {
                let g = sm.states[cur].gotos[nid];
                if (g >= 0) {
                    let nxt: usize = @intCast(g);
                    if (nxt < n && !visited[nxt]) {
                        visited[nxt] = true;
                        q[qt] = nxt;
                        qt += 1;
                    }
                }
                nid += 1;
            }
        }
    }

    return AutomatonStats {
        num_states: n,
        num_shift_edges: shifts,
        num_reduce_entries: reduces,
        num_goto_edges: gotos,
        num_accept_entries: accepts,
        num_conflicts: sm.numConflicts(),
        num_sccs: scc.num_components,
        max_scc_size: scc.max_component_size,
        num_reachable_states: reach,
        max_items_per_state: max_items,
        total_items: total_items,
    };
}

/// Export an LR(1)/LALR(1) automaton as a Graphviz DOT digraph for visual inspection.
pub fn exportAutomatonDot(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    try sb.pushStr(alloc, "digraph LRAutomaton {\n  rankdir=LR;\n  node [shape=box];\n");
    let s: usize = 0;
    while (s < sm.states.len) {
        try sb.pushStr(alloc, "  S");
        try sb.pushUsize(alloc, s);
        try sb.pushStr(alloc, " [label=\"State ");
        try sb.pushUsize(alloc, s);
        try sb.pushStr(alloc, " (");
        try sb.pushUsize(alloc, sm.states[s].items.len);
        try sb.pushStr(alloc, " items)\"];\n");

        let tid: usize = 0;
        while (tid < sm.num_terminals) {
            let act = sm.states[s].actions[tid];
            switch (act.kind) {
                ActionKindLR.Shift => {
                    try sb.pushStr(alloc, "  S");
                    try sb.pushUsize(alloc, s);
                    try sb.pushStr(alloc, " -> S");
                    try sb.pushUsize(alloc, act.target);
                    try sb.pushStr(alloc, " [label=\"");
                    try sb.pushStr(alloc, grammar.terminalName(tid));
                    try sb.pushStr(alloc, "\"];\n");
                },
                else => {},
            }
            tid += 1;
        }
        let nid: usize = 0;
        while (nid < sm.num_nonterminals) {
            let g = sm.states[s].gotos[nid];
            if (g >= 0) {
                try sb.pushStr(alloc, "  S");
                try sb.pushUsize(alloc, s);
                try sb.pushStr(alloc, " -> S");
                try sb.pushUsize(alloc, @intCast(g));
                try sb.pushStr(alloc, " [style=dashed, label=\"");
                try sb.pushStr(alloc, grammar.nonterminalName(nid));
                try sb.pushStr(alloc, "\"];\n");
            }
            nid += 1;
        }
        s += 1;
    }
    try sb.pushStr(alloc, "}\n");
    return try sb.toOwnedSlice(alloc);
}
